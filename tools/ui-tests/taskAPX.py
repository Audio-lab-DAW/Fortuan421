"""Task APX: the assistant's mixing and production skills (mix check, gain staging, EQ carving, mastering, drums, arrangement,
sound recipes, teaching mode) and the shared skill registry AIS. python3 tools/ui-tests/taskAPX.py [index.html]   (AL_CHROME=/usr/bin/google-chrome locally)"""
# for: task APX
import sys,os,time
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','remake'))
if os.environ.get('AL_CHROME'):
    from playwright.sync_api._generated import BrowserType
    _l=BrowserType.launch
    BrowserType.launch=lambda self,**k:_l(self,executable_path=os.environ['AL_CHROME'],**k)
from alab import AudioLab
al=AudioLab(sys.argv[1] if len(sys.argv)>1 else 'index.html');al.start()
K=[{'p':36,'s':b,'l':.25,'v':.95} for b in range(16)]
B=[{'p':33+(b//4%2)*5,'s':b+.5,'l':.4,'v':.9} for b in range(16)]
P=[{'p':p,'s':s,'l':3.9,'v':.7} for s in (0,4,8,12) for p in (57,60,64,69)]
L=[{'p':72+(i%5),'s':i*.5,'l':.45,'v':.85} for i in range(32)]
al.build({'bpm':124,'tracks':[{'name':'Drums','preset':'drums','clips':[{'start':0,'len':16,'notes':K}]},
 {'name':'Bass','preset':'sub','clips':[{'start':0,'len':16,'notes':B}]},
 {'name':'Pad','preset':'pad','clips':[{'start':0,'len':16,'notes':P}]},
 {'name':'Lead','preset':'saw','clips':[{'start':0,'len':16,'notes':L}]}]})
R=al.run;bad=[]
def ok(name,cond,info=''):
    print(('ok    ' if cond else 'FAIL  ')+name+(('  '+str(info)[:300]) if info else ''))
    if not cond:bad.append(name)
ok('registry has both skill sets',R("(()=>{const L=AIS.list.map(x=>x.id);return L.includes('acm')&&L.includes('apx')&&L.indexOf('acm')<L.indexOf('apx')})()"),R("AIS.list.map(x=>x.id)"))  # task ASG adds its skill ahead of these
ok('AI tools listed',R("['analyze_mix','fix_gain_staging','balance_mix','carve_eq','master_song','write_drums','list_drum_genres','arrange_song','sound_recipe','list_sound_recipes','set_teaching'].every(n=>AITOOLS.some(t=>t.name===n)&&typeof AIT[n]==='function')"))
ok('system prompt mentions the skills',R("AISYS().includes('analyze_mix')&&AISYS().includes('write_chords')"))
# loud song so gain staging has work: every fader up
R("S.tracks.forEach(t=>t.vol=1);S.loopRange=null;1")
t0=time.time();r=R("aiLocal('check my mix')");dt=time.time()-t0
ok('mix check answers in plain words',isinstance(r,str) and r.startswith('I listened to'),r)
ok('mix check is quick enough',dt<60,round(dt,1))
A=R("(()=>{const r=AMX_HOOKS.last();return{n:r.tracks.length,roles:r.tracks.map(t=>t.role),bus:r.bus.peak,lufs:r.bus.lufs,masks:r.masks.length,low:r.tracks.find(t=>t.name==='Bass').low}})()")
ok('analysis has every track with a role',A['n']==4 and A['roles'][0] in ('drums','kick') and A['roles'][1] in ('bass','sub') and A['roles'][2]=='pad',A)
ok('bass fundamental found in the low range',30<=A['low']<=120,A['low'])
ok('loudness is a number',-60<A['lufs']<0,A)
pk0=A['bus']
r=R("aiLocal('fix gain staging')")
ok('gain staging reply',isinstance(r,str) and ('Gain staged' in r or 'already fine' in r),r)
pk1=R("AMX_HOOKS.analyze({force:true}).then(r=>r.bus.peak)")
ok('mix peaks near -6 dBFS after gain staging',-8<=pk1<=-4.5,(pk0,pk1))
ok('faders untouched by gain staging',R("S.tracks.every(t=>t.vol===1)"))
# EQ carving
r=R("aiLocal('carve EQ space')")
ok('carving reply',isinstance(r,str) and ('Carved space' in r or 'no clashes' in r),r)
ok('pad got a low cut on an assistant Pro EQ',R("(()=>{const t=S.tracks.find(x=>x.name==='Pad'),f=t.fx.find(x=>x.type==='eq'&&x.apx);return!!f&&f.p.bands[0].on&&f.p.bands[0].f>=100})()"))
ok('bass kept its lows (rumble cut only)',R("(()=>{const t=S.tracks.find(x=>x.name==='Bass'),f=t.fx.find(x=>x.type==='eq'&&x.apx);return!f||f.p.bands[0].f<=30})()"))
ok('cuts never deeper than -6 dB',R("S.tracks.every(t=>t.fx.filter(f=>f.apx&&f.type==='eq').every(f=>f.p.bands.every(b=>b.g>=-6&&b.g<=2)))"))
# teaching mode
r=R("aiLocal('teach me')");ok('teaching on',R("AIS.teach===true&&UI.aisTeach===true"),r)
r=R("aiLocal('write house drums')")
ok('drums with a Why in teaching mode','Why:' in r and 'House' in r,r)
d=R("(()=>{const t=S.tracks.find(x=>x.id===APX.lastDr.tid),c=t.clips.find(x=>x.id===APX.lastDr.cid);/* review ASR: drums go to a free kit track, never over other clips */const k=c.notes.filter(n=>n.p===36&&n.s<4).map(n=>n.s);const o=c.notes.filter(n=>n.p===46&&n.s<4).map(n=>n.s);return{k,o,len:c.len,n:c.notes.length,cr:c.notes.some(n=>n.p===49)}})()")
ok('house kick on the four beats',[round(x) for x in d['k']]==[0,1,2,3],d)
ok('open hats on the off-beats',len(d['o'])==4 and all(abs(x%1-.5)<.05 for x in d['o']),d['o'])
ok('8 bars with a crash after the first phrase',d['len']==32 and d['cr'],d)
sw=R("(()=>{const c=S.tracks.find(x=>x.id===APX.lastDr.tid).clips.find(x=>x.id===APX.lastDr.cid);const h=c.notes.filter(n=>n.p===42&&n.s<1).map(n=>n.s).sort((a,b)=>a-b);return h})()")
ok('house swing moves the even 16ths late',len(sw)>=2 and sw[1]>0.26,sw)
r=R("aiLocal('teaching off')");ok('teaching off',R("AIS.teach===false"))
r=R("aiLocal('make a trap beat, 4 bars, no fills')")
ok('trap drums',isinstance(r,str) and 'Trap' in r,r)
ok('trap hat rolls (1/32)',R("(()=>{const c=S.tracks.find(x=>x.id===APX.lastDr.tid).clips.find(x=>x.id===APX.lastDr.cid);const h=c.notes.filter(n=>n.p===42).map(n=>n.s).sort((a,b)=>a-b);for(let i=1;i<h.length;i++)if(h[i]-h[i-1]<.15&&h[i]-h[i-1]>.05)return true;return false})()"))
ok('drum genres listed',len(R("JSON.parse(AIT.list_drum_genres())"))>=19)
# sound recipes
r=R("aiLocal('make a warm pad')")
ok('warm pad recipe',isinstance(r,str) and 'warm pad' in r.lower(),r)
ok('warm pad is a 5-voice wavetable with chorus and hall',R("(()=>{const t=S.tracks[S.tracks.length-1];return t.inst.preset==='wtab'&&t.inst.uni===5&&t.fx.some(f=>f.type==='chorus')&&t.fx.some(f=>f.type==='hall')})()"))
r=R("aiLocal('give me an 808')");ok('808 recipe has a pitch drop',R("(()=>{const t=S.tracks[S.tracks.length-1];return t.inst.preset==='sbass'&&t.inst.pa===12})()"),r)
ok('chord requests still go to the chords skill',R("aiLocal('lofi chords for 4 bars, stab').startsWith('Wrote')"))
# mastering
r=R("aiLocal('master it for techno')")
ok('master reply',isinstance(r,str) and r.startswith('Mastered for house'),r)
ch=R("(S.mfx||[]).filter(f=>f.apx).map(f=>f.type)")
ok('master chain in the right order',ch[0]=='eq' and ch[1] in ('comp','glue') and ch[-2:]==['limit','measure'] and 'imager' in ch,ch)
lu=R("(async()=>{const r=AMX_HOOKS.window(16);const b=await renderMix(24000,r.b0,r.b1,0,false,null,false);return AMX_HOOKS.lufs(b)})()")
ok('master lands near -8 LUFS',-10.5<=lu<=-6.5,lu)
ok('limiter ceiling for club',R("S.mfx.find(f=>f.apx&&f.type==='limit').p.ceil")==-0.3)
r=R("aiLocal('master for spotify')");ok('streaming master at -14',isinstance(r,str) and 'target -14' in r and abs(float(r.split(': ')[1].split(' ')[0])+14)<=1,r)
ok('a second master replaces the first chain',R("S.mfx.filter(f=>f.apx&&f.type==='limit').length")==1)
# arrangement
R("S.mfx=[];S.loopRange={a:0,b:16};1")
n0=R("S.tracks.reduce((a,t)=>a+t.clips.length,0)")
r=R("aiLocal('arrange my loop into a club track')")
ok('arrangement reply',isinstance(r,str) and r.startswith('Arranged'),r)
sec=R("S.sections.map(s=>s.name)")
ok('club sections',sec[:3]==['Intro','Groove','Breakdown'] and 'Drop 2' in sec,sec)
ok('song is long now',R("Math.ceil(songEnd()/4)")>=100,R("Math.ceil(songEnd()/4)"))
ok('no bass in the breakdown',R("(()=>{const s=S.sections.find(x=>x.name==='Breakdown'),t=S.tracks.find(x=>x.name==='Bass');return!t.clips.some(c=>c.start<s.start+s.len-1e-6&&c.start+c.len>s.start+1e-6)})()"))
ok('risers and impacts on the FX track',R("(()=>{const t=S.tracks.find(x=>x.inst&&x.inst.preset==='sfx');return!!t&&t.clips.some(c=>c.name==='riser')&&t.clips.some(c=>c.name==='impact')})()"))
ok('snare roll in the build',R("(()=>{const s=S.sections.find(x=>x.name==='Build'),t=S.tracks.find(x=>x.name==='Drums');const c=t.clips.filter(c=>c.start>=s.start-1e-6&&c.start<s.start+s.len);return c.some(x=>x.notes.filter(n=>n.p===38).length>8)})()"))
ok('one undo takes the arrangement back',R("(()=>{undo();return Math.ceil(songEnd()/4)})()")<=8,R("Math.ceil(songEnd()/4)"))
# AI tool path awaits the analyser
j=R("AIT.analyze_mix({}).then(x=>JSON.parse(x))")
ok('analyze_mix tool returns JSON',isinstance(j,dict) and len(j['tracks'])>=4 and 'masking' in j,list(j.keys()) if isinstance(j,dict) else j)
ok('explain what you did',isinstance(R("aiLocal('what did you do')"),str))
# chat chips
R("aiOpen(true);1");al.page.wait_for_timeout(300)
chips=R("[...document.querySelectorAll('#aip .aiq [data-aiq]')].map(b=>b.dataset.aiq)")
ok('chat chips: skills and teach toggle',all(x in chips for x in ['Check my mix','Write drums','Teach me','Write chords for 8 bars']),chips)
ok('old rules still work',R("aiLocal('tempo 128')").startswith('Tempo set'))
ok('fallback mentions the new skills','check my mix' in R("aiLocal('xyzzy')"))
al.stop() if hasattr(al,'stop') else None
print('PASS' if not bad else 'FAIL '+str(len(bad))+': '+', '.join(bad))
sys.exit(1 if bad else 0)
