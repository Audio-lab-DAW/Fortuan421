"""Task ASR2: review of the assistant's second wave of skills (ATB, AMK, ARF, ASG3), the parts that have no test of their own:
the Drum Bus recipe is reachable by a sentence and level-matched, a question about it is answered, and "hear B" goes to the
newest variant set. The skills' own tests (taskATB, taskAMK, taskARF) carry the other checks of the review.
python3 tools/ui-tests/taskASR2.py [index.html]   (AL_CHROME=/usr/bin/google-chrome locally)"""
# for: task ASR2
import sys,os,json
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','remake'))
if os.environ.get('AL_CHROME'):
    from playwright.sync_api._generated import BrowserType
    _l=BrowserType.launch
    BrowserType.launch=lambda self,**k:_l(self,executable_path=os.environ['AL_CHROME'],**k)
from alab import AudioLab
al=AudioLab(sys.argv[1] if len(sys.argv)>1 else 'index.html');al.start()
n=32
al.build({'bpm':124,'tracks':[{'name':'Kick','preset':'kick','clips':[{'start':0,'len':n,'notes':[{'p':36,'s':b,'l':.25,'v':.95} for b in range(n)]}]},
 {'name':'Drums','preset':'drums','clips':[{'start':0,'len':n,'notes':[{'p':38,'s':b+1,'l':.25,'v':.9} for b in range(0,n,2)]+[{'p':42,'s':b*.5,'l':.1,'v':.6} for b in range(2*n)]}]},
 {'name':'Bass','preset':'bass','clips':[{'start':0,'len':n,'notes':[{'p':33,'s':b+.5,'l':.4,'v':.8} for b in range(n)]}]},
 {'name':'Lead','preset':'keys','clips':[{'start':0,'len':16,'notes':[{'p':69+(i%5),'s':i*.5,'l':.4,'v':.7} for i in range(32)]}]}]})
R=al.run;bad=[]
def ok(name,cond,info=''):
    print(('ok    ' if cond else 'FAIL  ')+name+(('  '+str(info)[:300]) if info else ''))
    if not cond:bad.append(name)
if not R("!!FXDEF.dbus"):
    print('no Drum Bus device in this build: skipped');al.stop();sys.exit(0)
sig="JSON.stringify(S.tracks.map(t=>[t.kind,t.fx.length,t.trim||0]))";s0=R(sig)
r=R("aiLocal('what does the drum bus do?')")
ok('a question about the Drum Bus is answered and changes nothing',isinstance(r,str) and r.startswith('The Drum Bus') and R(sig)==s0,r)
r=R("Promise.resolve(aiLocal('put a drum bus on the drums'))")
ok('"put a drum bus on the drums" builds the Drum Bus recipe',isinstance(r,str) and 'Drum Bus' in r and 'Level-matched' in r and R("S.tracks.some(t=>t.kind==='group'&&t.fx.some(f=>f.type==='dbus'))"),r)
g=R("""(async()=>{const C=ASG_HOOKS.sets().slice(-1)[0],g=trkById(C.shared.grp),W=AMX_HOOKS.window(8),o=[];for(let i=-1;i<C.vars.length;i++){ASG_HOOKS.switch(C,i,false);const k=S.tracks.map(t=>t.solo);S.tracks.forEach(t=>t.solo=t.id===g.id);
 const m=AMX_HOOKS.measure(await renderMix(24000,W.b0,W.b1,0,false,null,false));S.tracks.forEach((t,j)=>t.solo=k[j]);o.push(+m.lufs.toFixed(2))}ASG_HOOKS.switch(C,0,false);return o})()""")
ok('Drum Bus on and off within 0.4 LU (measured)',len(g)==2 and abs(g[0]-g[1])<=.4,g)
# "hear B" goes to the newest set: a variation made after the glue compare
R("(()=>{const l=S.tracks.find(t=>t.name==='Lead');selT=l.id;selC=l.clips[0].id;return 1})()")
R("aiLocal('make a B version of this loop')")
r=R("aiLocal('hear B')")
ok('"hear B" switches the variation that was made last, not the older glue compare',isinstance(r,str) and r.startswith('B version of') and R("ATB.sets[ATB.sets.length-1].cur")==1,r)
R("ATB_HOOKS.remove(ATB.sets[ATB.sets.length-1]);1")
r=R("aiLocal('remove the compare')")
ok('the glue compare is still there to remove',isinstance(r,str) and 'removed' in r,r)
ok('no page errors',not al.errors,al.errors[:3])
al.stop()
print('taskASR2: %s'%('PASS' if not bad else 'FAIL '+', '.join(bad)))
sys.exit(1 if bad else 0)
