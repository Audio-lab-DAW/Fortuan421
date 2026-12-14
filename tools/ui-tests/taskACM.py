"""Task ACM: the assistant writes chords from the chord sets and melodies with the Generate engine (built-in rules and AI tools),
and is reachable from the piano roll. python3 tools/ui-tests/taskACM.py [index.html]   (AL_CHROME=/usr/bin/google-chrome locally)"""
# for: task ACM
import sys,os
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','remake'))
if os.environ.get('AL_CHROME'):
    from playwright.sync_api._generated import BrowserType
    _l=BrowserType.launch
    BrowserType.launch=lambda self,**k:_l(self,executable_path=os.environ['AL_CHROME'],**k)
from alab import AudioLab
al=AudioLab(sys.argv[1] if len(sys.argv)>1 else 'index.html');al.start()
al.build({'bpm':120,'tracks':[{'name':'Drums','preset':'drums','clips':[{'start':0,'len':8,'notes':[{'p':36,'s':0,'l':.25,'v':.8}]}]},
 {'name':'Keys','preset':'keys','clips':[{'start':0,'len':16,'notes':[]}]}]})
R=al.run;W=al.page.wait_for_timeout;bad=[]
def ok(name,cond,info=''):
    print(('ok    ' if cond else 'FAIL  ')+name+(('  '+str(info)) if info else ''))
    if not cond:bad.append(name)
ok('hook in place',R("typeof ACM_HOOKS==='object'&&ACM_HOOKS.info().sets>=48"),R("ACM_HOOKS.info().sets"))
ok('style words find sets',R("[ACM_HOOKS.findSet('neo soul chords').name,ACM_HOOKS.findSet('some deep house chords').name,ACM_HOOKS.findSet('jazz please').name,ACM_HOOKS.findSet('trap beat').name]"))
ok('AI tools listed',R("['list_chord_sets','write_chords','write_melody','load_chord_set','open_generate'].every(n=>AITOOLS.some(t=>t.name===n)&&typeof AIT[n]==='function')"))
ok('system prompt mentions music tools',R("AISYS().includes('write_chords')"))
# built-in rule: chords on a new track
R("S.loopRange=null;pos=0;1")
r=R("aiLocal('neo-soul chords for 8 bars')")
ok('rule writes chords',isinstance(r,str) and r.startswith('Wrote'),r)
t=R("(()=>{const t=S.tracks.find(x=>x.name==='Chords');const c=t&&t.clips[0];return t?{n:c.notes.length,len:c.len,lo:Math.min(...c.notes.map(n=>n.p)),hi:Math.max(...c.notes.map(n=>n.p))}:null})()")
ok('chords clip 8 bars in a playable range',t and t['len']==32 and t['n']>=24 and 44<=t['lo'] and t['hi']<=80,t)
ok('song chord track written',R("Array.isArray(S.chords)&&S.chords.length===8&&S.chords.every(x=>typeof x.r==='number'&&FTC.Q[x.q])"),R("S.chords&&S.chords.map(x=>x.q).join(',')"))
# voice leading: neighbouring chords move little
mv=R("(()=>{const V=ACM_HOOKS.voice([{r:0,q:'maj'},{r:7,q:'maj'},{r:9,q:'min'},{r:5,q:'maj'}]);let m=0;for(let i=1;i<V.length;i++){const a=V[i-1].ns,b=V[i].ns;m=Math.max(m,...b.map(p=>Math.min(...a.map(q=>Math.abs(p-q)))))}return m})()")
ok('voice leading moves each note at most 4 semitones',mv<=4,mv)
r=R("aiLocal('a melody over the chords')")
ok('rule writes a melody',isinstance(r,str) and 'following the chords' in r and not r.startswith('Wrote C'),r)
ok('melody keeps the neo-soul chords and key',R("S.chords.length===8&&S.chords[0].q==='min7'") and 'C dorian' in r,r)
fit=R("(()=>{const t=S.tracks.find(x=>x.name==='Melody'),c=t.clips[0];let on=0,n=0;for(const x of c.notes){if(Math.abs(x.s%1)>1e-6)continue;const h=ftcAt(c.start+x.s-(c.off||0));if(!h)continue;n++;if(h.pcs.includes(((x.p%12)+12)%12))on++}return[on,n]})()")
ok('melody lands on chord notes on the beats',fit[1]>0 and fit[0]>=fit[1]*.8,fit)
r2=R("aiLocal('try another')")
ok('try another rewrites the same clip',isinstance(r2,str) and r2.startswith('Another one') and R("S.tracks.filter(x=>x.name==='Melody').length")==1,r2)
r=R("aiLocal('write a bass line')")
ok('bass line in the bass range',R("(()=>{const t=S.tracks.find(x=>x.name==='Bass line');return!!t&&t.clips[0].notes.length>0&&Math.max(...t.clips[0].notes.map(n=>n.p))<=52})()"),r)
r=R("aiLocal('chords 1 4 5 1 in A minor, pop')")
ok('explicit pads and key',isinstance(r,str) and 'Am Dm Em Am' in r and 'A minor' in r,r)
r=R("aiLocal('which chord sets are there for house')")
ok('lists chord sets',isinstance(r,str) and 'Deep house' in r,r[:160])
r=R("aiLocal('load the Trance chord set')")
ok('loads a chord set',isinstance(r,str) and 'Trance' in r and R("cmbMeta(cmbCfg().p).name")=='Trance',r)
ok('old rules still work',R("aiLocal('tempo 128')").startswith('Tempo set'))
ok('fallback mentions chords',('chord' in R("aiLocal('xyzzy')")))
# AI tool path
r=R("AIT.write_chords({set:'Lofi',bars:4,style:'stab',start_bar:9})")
ok('tool write_chords',isinstance(r,str) and 'Lofi' in r,r)
r=R("AIT.write_melody({role:'hook',genre:'Trap',start_bar:9,bars:4})")
ok('tool write_melody',isinstance(r,str) and 'hook' in r,r)
ok('tool list_chord_sets',len(R("JSON.parse(AIT.list_chord_sets({find:'jazz'}))"))>=2)
# piano roll: button and writing into the open clip
R("(()=>{const t=S.tracks.find(x=>x.name==='Keys');openPR(t,t.clips[0]);return 1})()");W(400)
ok('assistant button in the piano roll Create group',R("(()=>{const b=document.getElementById('acmPR');return!!b&&!!b.querySelector('svg')&&(!document.querySelector('.ptbG[data-g=\"make\"]')||!!b.closest('.ptbG[data-g=\"make\"]'))})()"))
R("document.getElementById('acmPR').click();1");W(200)
ok('button opens the chat with piano roll chips',R("AI.open&&[...document.querySelectorAll('#aip .aiq [data-aiq]')].some(b=>b.dataset.aiq==='Melody over these chords')"))
n0=R("prClip().c.notes.length")
r=R("(()=>{ACM.chc=null;return aiLocal('jazz chords with bass, strum')})()")
ok('chords go into the open clip',R("prClip().c.notes.length")>n0 and 'open clip' in r,r)
ok('one undo step per turn',R("(()=>{AI.turnPushed=false;aiLocal('another one');const a=prClip().c.notes.length;undo();const b=prClip().c.notes.length;return a>0&&b>0})()"))
r=R("(()=>{AI.turnPushed=false;ACM.chc=null;return aiLocal('melody over these chords')})()")
ok('melody from a chords clip goes on a new track under it',R("prClip().c.notes.length")>0 and 'new track' in r and R("(()=>{const o=prClip();return acmIsChordClip(o.c)})()"),r)
R("document.getElementById('acmPR').click();1");W(100)
ok('button closes the chat',not R("AI.open"))
r=R("aiLocal('open generate with trap 808')")
ok('opens Generate with a preset',isinstance(r,str) and 'Generate' in r and R("FTG.open&&GNX.g==='Trap'&&GNX.role==='b808'"),r)
errs=list(al.errors)
ok('no page errors',not errs,errs[:3])
print('ALL OK' if not bad else 'FAILED: '+', '.join(bad))
al.stop() if hasattr(al,'stop') else None
sys.exit(1 if bad else 0)
