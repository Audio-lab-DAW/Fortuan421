"""Task ATB: the assistant's transitions kit, bass locked to the kick, variation maker and shared spaces.
python3 tools/ui-tests/taskATB.py [index.html]   (AL_CHROME=/usr/bin/google-chrome locally)"""
# for: task ATB
import sys,os
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','remake'))
if os.environ.get('AL_CHROME'):
    from playwright.sync_api._generated import BrowserType
    _l=BrowserType.launch
    BrowserType.launch=lambda self,**k:_l(self,executable_path=os.environ['AL_CHROME'],**k)
from alab import AudioLab
al=AudioLab(sys.argv[1] if len(sys.argv)>1 else 'index.html');al.start()
kick=[{'p':36,'s':b+o,'l':.25,'v':.9} for b in range(0,32,1) for o in ([0] if b%4!=3 else [0,.5])]
al.build({'bpm':126,'tracks':[{'name':'Drums','preset':'drums','clips':[{'start':0,'len':32,'notes':kick+[{'p':38,'s':b+1,'l':.25,'v':.8} for b in range(0,32,2)]}]},
 {'name':'Bass','preset':'bass','clips':[{'start':0,'len':32,'notes':[{'p':33,'s':b+.5,'l':.4,'v':.8} for b in range(32)]}]},
 {'name':'Pad','preset':'pad','clips':[{'start':0,'len':32,'notes':[{'p':57,'s':0,'l':16,'v':.7},{'p':60,'s':0,'l':16,'v':.7},{'p':64,'s':0,'l':16,'v':.7},{'p':55,'s':16,'l':16,'v':.7},{'p':59,'s':16,'l':16,'v':.7},{'p':62,'s':16,'l':16,'v':.7}]}]},
 {'name':'Lead','preset':'keys','clips':[{'start':0,'len':16,'notes':[{'p':69+(i%5),'s':i*.5,'l':.4,'v':.6+.05*(i%4)} for i in range(32)]}]}]})
R=al.run;bad=[]
def ok(name,cond,info=''):
    print(('ok    ' if cond else 'FAIL  ')+name+(('  '+str(info)) if info else ''))
    if not cond:bad.append(name)
ok('skills registered',R("typeof ATB_HOOKS==='object'&&['atr','abl','avm','asp','atbset'].every(id=>AIS.list.some(x=>x.id===id))"))
ok('AI tools listed',R("['transitions','bass_lock','variation','spaces','variant_sets'].every(n=>AITOOLS.some(t=>t.name===n)&&typeof AIT[n]==='function')"))
ok('system prompt mentions the tools',R("AISYS().includes('bass_lock')&&AISYS().includes('transitions')"))
# questions never edit
sig=R("JSON.stringify([S.tracks.length,S.tracks.map(t=>t.clips.map(c=>(c.notes||[]).length+JSON.stringify(c.env||{})))])")
for q in ["what is a good transition into the drop?","how should the bass line up with the kick?","why make a B version of a loop?","how many reverbs should I use?"]:
    r=R("aiLocal(%r)"%q)
    ok('question does not edit: '+q,isinstance(r,str) and R("ATB.sets.length")==0 and R("JSON.stringify([S.tracks.length,S.tracks.map(t=>t.clips.map(c=>(c.notes||[]).length+JSON.stringify(c.env||{})))])")==sig,str(r)[:80])
# transitions
drumn=R("S.tracks[0].clips[0].notes.length")
r=R("aiLocal('add a transition into bar 9')")
ok('transitions: three variants',isinstance(r,str) and r.startswith('Transition into bar 9: A Fill, crash and reverse tail') and ' B Filter sweep' in r and ' C Tape stop' in r,str(r)[:200])
st=R("(()=>{const C=ATB.sets[ATB.sets.length-1],d=S.tracks[0].clips[0];return{cur:C.cur,notes:d.notes.length,fx:S.tracks.filter(t=>t.name==='FX').length}})()")
ok('A on: fill notes added, fx hit added',st['cur']==0 and st['notes']>drumn,st)
R("aiLocal('hear B')")
st=R("(()=>{const p=S.tracks[2].clips[0],d=S.tracks[0].clips[0];return{notes:d.notes.length,cut:(p.env&&p.env.cut)||null,vol:(d.env&&d.env.vol)||null}})()")
ok('B: A reverted, sweep + gap written',st['notes']==drumn and st['cut'] and st['vol'],st)
cut=st['cut']
ok('sweep returns to open on the downbeat of bar 9',cut[-1]['v']>=.99 or cut[-1]['b']>=31.9,cut)
R("aiLocal('hear C')")
ok('C: tape stop fades volume to 0 just before bar 9',R("(()=>{const p=S.tracks[2].clips[0];const e=p.env.vol;return !!e&&e.some(x=>x.v===0)&&p.env.cut&&true})()"))
R("aiLocal('hear A')")
ok('back to A: B and C envelopes gone',R("!S.tracks[2].clips[0].env||!S.tracks[2].clips[0].env.cut"))
R("ATB_HOOKS.remove(ATB.sets[ATB.sets.length-1]);1")
r=R("aiLocal('tape stop and a fill at bar 9')")
ok('named parts: only those, as variants',isinstance(r,str) and 'tape' in r.lower() and 'fill' in r.lower(),str(r)[:200])
R("ATB_HOOKS.remove(ATB.sets[ATB.sets.length-1]);1")
ok('remove leaves the song as it was',R("S.tracks[0].clips[0].notes.length")==drumn and R("S.tracks.every(t=>t.clips.every(c=>!c.env||!c.env.cut&&!c.env.vol))"),R("[S.tracks[0].clips[0].notes.length,S.tracks.map(t=>t.name+JSON.stringify(t.clips.map(c=>c.env)))]"))
# bass lock
kb=R("ATB_HOOKS.kickHits(0,32).length")
ok('kick hits are read from the drum kit',kb>=32,kb)
r=R("aiLocal('lock the bass to the kick pattern for 8 bars')")
ok('bass lock: three variants',isinstance(r,str) and r.startswith('Bass locked to the kick: A Between the kicks') and ' B On the kick' in r and ' C Pushing' in r,str(r)[:220])
res=R("(()=>{const C=ATB.sets[ATB.sets.length-1],b=S.tracks.find(t=>t.name==='Bass'),hits=ATB_HOOKS.kickHits(0,32);const out=[];C.vars.forEach((v,i)=>{ATB_HOOKS.switch(C,i,false);const c=b.clips.find(x=>/Bass lock/.test(x.name));const ns=c?c.notes:[];const onKick=ns.filter(n=>hits.some(h=>Math.abs(h-(c.start+n.s))<.02)).length;const mv=ns.length?ns.reduce((s,n)=>s+n.v*n.l,0):0;out.push({n:ns.length,onKick,mv:+mv.toFixed(2),mute:b.clips.filter(x=>x.mute).length})});return out})()")
ok('A plays in the gaps (no note on a kick hit)',res[0]['n']>0 and res[0]['onKick']==0,res[0])
ok('B plays on the kick hits',res[1]['n']>0 and res[1]['onKick']==res[1]['n'],res[1])
ok('C leads into the kick (none on a hit)',res[2]['n']>0 and res[2]['onKick']==0,res[2])
ok('level matched: total length x velocity within 35 %',max(r['mv'] for r in res)/max(.01,min(r['mv'] for r in res))<1.35,[r['mv'] for r in res])
ok('original bass clip muted under a variant',res[0]['mute']>=1)
R("ATB_HOOKS.switch(ATB.sets[ATB.sets.length-1],-1,false);1")
ok('off: original bass back',R("S.tracks.find(t=>t.name==='Bass').clips.every(c=>!c.mute)"))
R("ATB_HOOKS.remove(ATB.sets[ATB.sets.length-1]);1")
# no drums -> a clear message
r=R("(()=>{const d=S.tracks[0];const k=d.clips;d.clips=[];const m=aiLocal('lock the bass to the kick');d.clips=k;return m})()")
ok('no kick: says to write drums first',isinstance(r,str) and 'kick pattern' in r,str(r)[:120])
# variation maker
R("(()=>{const l=S.tracks.find(t=>t.name==='Lead');selT=l.id;selC=l.clips[0].id;return 1})()")
n0=R("S.tracks.find(t=>t.name==='Lead').clips.length")
r=R("aiLocal('make a B version of this loop')")
ok('variation: three variants',isinstance(r,str) and r.startswith('B version of') and 'Rhythm shift' in r and 'Inversion' in r and 'Octave and fewer notes' in r,str(r)[:200])
v=R("(()=>{const l=S.tracks.find(t=>t.name==='Lead'),C=ATB.sets[ATB.sets.length-1],o=l.clips[0],out=[];C.vars.forEach((x,i)=>{ATB_HOOKS.switch(C,i,false);const b=l.clips.find(c=>c!==o&&/ B \\(/.test(c.name));out.push({n:b.notes.length,start:b.start,mv:b.notes.reduce((s,n)=>s+n.v,0)/b.notes.length,n0:o.notes.length,same:l.clips.length})});return{out,omv:o.notes.reduce((s,n)=>s+n.v,0)/o.notes.length}})()")
ok('B clip starts right after the original',all(x['start']==16 for x in v['out']),v['out'][0])
ok('octave variant has fewer notes, others the same count',v['out'][2]['n']<v['out'][2]['n0'] and v['out'][0]['n']==v['out'][0]['n0'])
ok('average velocity kept (+-6 %)',all(abs(x['mv']-v['omv'])<.06*v['omv']+.01 for x in v['out']),v)
ok('only one B clip at a time',all(x['same']==n0+1 for x in v['out']))
r=R("aiLocal('take B')")
ok('take B keeps one and drops the set',isinstance(r,str) and r.startswith('Kept B') and R("ATB.sets.length")==0 and R("S.tracks.find(t=>t.name==='Lead').clips.length")==n0+1,r)
# chords: inversion path
R("(()=>{const p=S.tracks.find(t=>t.name==='Pad');selT=p.id;selC=p.clips[0].id;return 1})()")
r=R("aiLocal('make a B version of the pad with an inversion')")
ok('inversion on chords raises the lowest note',R("(()=>{const C=ATB.sets[ATB.sets.length-1],p=S.tracks.find(t=>t.name==='Pad'),o=p.clips[0],b=p.clips.find(c=>c!==o);const lo=Math.min(...o.notes.map(n=>n.p)),lb=Math.min(...b.notes.map(n=>n.p));return C.vars.length===1&&lb>lo})()"),str(r)[:160])
R("ATB_HOOKS.remove(ATB.sets[ATB.sets.length-1]);1")
# spaces
r=R("aiLocal('set up shared spaces and replace the reverbs on every track')")
ok('spaces: three variants and returns',isinstance(r,str) and r.startswith('Shared spaces: A Tight and clean') and R("S.tracks.filter(t=>t.kind==='return'&&t.atb).length")==3,str(r)[:200])
sp=R("(()=>{const C=ATB.sets[ATB.sets.length-1],bs=60/S.bpm,room=S.tracks.find(t=>t.atb==='room').fx[0].p,hall=S.tracks.find(t=>t.atb==='hall').fx[0].p,echo=S.tracks.find(t=>t.atb==='echo').fx[0].p,out=[];C.vars.forEach((v,i)=>{ATB_HOOKS.switch(C,i,false);out.push({room:room.decay,hall:hall.decay,pre:room.predelay,echo:echo.time,bs})});return out})()")
ok('room decay is a tempo multiple (0.75 beat, tight)',abs(sp[0]['room']-.75*sp[0]['bs'])<.01,sp[0])
ok('hall decay is one bar in A',abs(sp[0]['hall']-4*sp[0]['bs'])<.01,sp[0])
ok('echo A is a quarter note, B a dotted eighth',abs(sp[0]['echo']-sp[0]['bs'])<.01 and abs(sp[1]['echo']-.75*sp[0]['bs'])<.01,[sp[0]['echo'],sp[1]['echo']])
ok('variants differ in decay',sp[0]['hall']<sp[1]['hall']<sp[2]['hall'])
ok('kick and bass stay dry, pad feeds the hall',R("(()=>{const hall=S.tracks.find(t=>t.atb==='hall'),b=S.tracks.find(t=>t.name==='Bass'),p=S.tracks.find(t=>t.name==='Pad');return !(b.sends&&b.sends[hall.id]>0)&&p.sends[hall.id]>0})()"))
ok('hall send is level-compensated (longer decay, lower send)',R("(()=>{const C=ATB.sets[ATB.sets.length-1],hall=S.tracks.find(t=>t.atb==='hall'),p=S.tracks.find(t=>t.name==='Pad'),out=[];C.vars.forEach((v,i)=>{ATB_HOOKS.switch(C,i,false);out.push(p.sends[hall.id])});return out[2]<out[0]})()"))
R("(()=>{const p=S.tracks.find(t=>t.name==='Pad');p.fx.push(Object.assign(mkFx('reverb'),{id:'tRv'}));return 1})()")
r=R("aiLocal('set up shared spaces and replace the reverbs on every track')")
ok('per-track reverb bypassed while a variant is on and back on when off',R("(()=>{const f=S.tracks.find(t=>t.name==='Pad').fx.find(x=>x.id==='tRv'),C=ATB.sets[ATB.sets.length-1];const a=f.on;ATB_HOOKS.switch(C,-1,false);return a===false&&f.on!==false})()"),str(r)[:160])
R("while(ATB.sets.length)ATB_HOOKS.remove(ATB.sets[0]);1")
# chips
R("(()=>{const b=document.getElementById('bAI');if(b)b.click();else aiOpen();return 1})()");al.page.wait_for_timeout(300)
R("aiLocal('make a B version of this loop')|0;1")
R("aiRender();aisChips();1")
ch=R("[...document.querySelectorAll('#aip .aiq .atbB')].map(b=>b.textContent)")
ok('chips in the chat',len(ch)>=4 and ch[0].startswith('A '),ch)
R("document.querySelector('#aip .aiq .atbB[data-atb=\"p1\"]').click();1")
ok('chip switches at once',R("ATB.sets[ATB.sets.length-1].cur")==1)
R("while(ATB.sets.length)ATB_HOOKS.remove(ATB.sets[0]);1")
ok('other skills still reachable (sidechain, drums)',R("typeof aiLocal('sidechain the bass to the kick')")=='string' and R("AIS.list[0].id")=='asg')
ok('old rules still work',R("aiLocal('tempo 128')").startswith('Tempo set'))
# undo drops the sets (they hold the old objects) without errors
R("aiLocal('make a B version of this loop')");R("(()=>{undo();return 1})()")
ok('undo drops the variant sets',R("ATB.sets.length")==0)
al_r=R("aiLocal('hear B')");ok('hear B with no set is not ours',not (isinstance(al_r,str) and al_r.startswith('Transition')),str(al_r)[:80])
print('taskATB: %s'%('PASS' if not bad else 'FAIL '+', '.join(bad)))
al.stop();sys.exit(1 if bad else 0)
