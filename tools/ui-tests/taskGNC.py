"""Task GNC: Generate window stage 2: Chords tab (progressions, voicings, rhythms, writes the song's chord track), 20 genres, own presets.
python3 tools/ui-tests/taskGNC.py [index.html]   (AL_CHROME=/usr/bin/google-chrome to use a local Chrome)"""
# for: task GNC
import sys,os
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','remake'))
if os.environ.get('AL_CHROME'):
    from playwright.sync_api._generated import BrowserType
    _l=BrowserType.launch
    BrowserType.launch=lambda self,**k:_l(self,executable_path=os.environ['AL_CHROME'],**k)
from alab import AudioLab
al=AudioLab(sys.argv[1] if len(sys.argv)>1 else 'index.html');al.start()
al.build({'bpm':120,'tracks':[{'name':'Keys','preset':'pluck','clips':[{'start':0,'len':16,'notes':[{'p':60,'s':0,'l':1,'v':.8}]}]},
 {'name':'Bass','preset':'bass','clips':[{'start':0,'len':16,'notes':[]}]}]})
R=al.run;W=al.page.wait_for_timeout;bad=[]
def ok(name,cond,info=''):
    print(('ok    ' if cond else 'FAIL  ')+name+(('  '+str(info)) if info else ''))
    if not cond:bad.append(name)
G="FT_HOOKS.generators.gnx"
R("(()=>{const t=S.tracks[0];openPR(t,t.clips[0]);ftgOpen();return 1})()");W(300)
ok('20 genres',R("FTG.el.querySelectorAll('[data-a=\"g.genre\"] option').length")==20)
ok('Chords tab and chord roles',R("!!FTG.el.querySelector('[data-tab=\"ch\"]')&&!!FTG.el.querySelector('[data-a=\"g.role\"] option[value=\"pad\"]')"))
R("(()=>{const r=FTG.el.querySelector('[data-a=\"g.role\"]');r.value='keys';r.dispatchEvent(new Event('change',{bubbles:true}));return 1})()");W(100)
ok('Keys preset opens the Chords tab',R("FTG.tab==='ch'&&!FTG.el.querySelector('[data-pane=\"ch\"]').hidden"))
names=R("FTG.el.querySelector('[data-a=\"ch.chips\"]').textContent")
ok('House chords in A minor shown',names.startswith('Am7'),names)
R("Object.assign(FTG.ch,{prog:'c:pop',ext:'tri',voi:'block',rh:'whole',bpc:1,oct:60});1")
roots=R("(()=>{const ns="+G+".chordMake(prClip());return[0,4,8,12].map(b=>ns.filter(n=>Math.abs(n.s-b)<.01).map(n=>n.p%12).sort((x,y)=>x-y))})()")
ok('Pop I V vi IV in A minor = C G Am F',roots==[[0,4,7],[2,7,11],[0,4,9],[0,5,9]],roots)
R("FTG.ch.voi='lead';1")
mv=R("(()=>{const ns="+G+".chordMake(prClip());const bars=[0,4,8,12].map(b=>ns.filter(n=>Math.abs(n.s-b)<.01).map(n=>n.p).sort((x,y)=>x-y));let m=0;for(let i=1;i<4;i++)for(let k=0;k<3;k++)m=Math.max(m,Math.abs(bars[i][k]-bars[i-1][k]));return m})()")
ok('smooth voicing moves each voice at most 5 semitones',mv<=5,mv)
R("FTG.ch.ext='7';1")
ok('7ths add a fourth note',R("(()=>{const ns="+G+".chordMake(prClip());return ns.filter(n=>Math.abs(n.s)<.01).length})()")==4)
for rh,cond in [('stab',"ns.every(n=>Math.abs((n.s%1)-.5)<.01)"),('arp',"ns.length>=60"),('strum',"new Set(ns.filter(n=>n.s<1).map(n=>n.s.toFixed(2))).size>=3"),('push',"ns.some(n=>Math.abs(n.s-3.5)<.01)")]:
    ok('rhythm '+rh,R("(()=>{FTG.ch.rh='%s';const ns=%s.chordMake(prClip());return %s})()"%(rh,G,cond)))
R("Object.assign(FTG.ch,{rh:'whole',song:true});S.chords=[];1")
n=R("ftgRun('ch')")
sc=R("S.chords.map(c=>c.r+':'+c.q)")
ok('Generate writes clip and song chord track',n>0 and sc==['0:maj7','7:dom7','9:min7','5:maj7'],(n,sc))
ok('one undo step for both',R("(()=>{undo();const a=S.chords.length,b=prClip().c.notes.length;redo();return a===0&&b===1})()"))
# Euclid bass follows the chords now on the song track
R("(()=>{const t=S.tracks[1];openPR(t,t.clips[0]);GNX.role='sub';"+G+".preset();return 1})()");W(200)
br=R("(()=>{const ns="+G+".make('eu',prClip());return[0,1,2,3].map(b=>{const n=ns.find(n=>n.s>=b*4&&n.s<b*4+4);return n?n.p%12:-1})})()")
ok('sub bass follows the new song chords C G Am F',br==[0,7,9,5],br)
# chord track as a source
R("(()=>{const t=S.tracks[0];openPR(t,t.clips[0]);FTG.ch.prog='track';return 1})()");W(100)
ok('song chord track as source',R(G+".chords(prClip()).map(h=>h.r).join()")=='0,7,9,5')
# own presets
R("localStorage.removeItem('fortuan.gnx.presets');FTG.tab='ch';FTG.ch.voi='spread';1")
R("(()=>{askText=async()=>'My pads';return 1})()")
R(G+".save();1");W(200)
ok('preset saved and listed',R("FT_HOOKS.generators.gnx.user().length===1&&!!FTG.el.querySelector('[data-a=\"g.role\"] option[value=\"u:0\"]')"))
R("FTG.ch.voi='block';FTG.tab='eu';1")
R("(()=>{const r=FTG.el.querySelector('[data-a=\"g.role\"]');r.value='u:0';r.dispatchEvent(new Event('change',{bubbles:true}));return 1})()");W(100)
ok('preset loads its settings',R("FTG.ch.voi==='spread'&&FTG.tab==='ch'&&FTG.el.querySelector('[data-a=\"g.role\"]').value==='u:0'"))
R("FTG.el.querySelector('[data-a=\"udel\"]').click();1");W(100)
ok('preset deleted',R("FT_HOOKS.generators.gnx.user().length===0"))
# preview with chords
R("FTG.ch.prog='g0';FTG.tab='ch';"+G+".prevOn();1");W(300)
ok('chords preview plays',R("play.on&&!!GNX.prev&&GNX.prev.kind==='ch'"))
R("ftgClose();1");W(100)
ok('preview closed restores',R("!play.on&&!GNX.prev"))
R("ftgOpen();FTG.tab='ch';ftgPaint();1");W(200)
al.screenshot('/tmp/gnxshots/chords.png')
ok('no page errors',not al.errors,al.errors[:3])
al.stop()
print('FAILED: '+', '.join(bad) if bad else 'all passed');sys.exit(1 if bad else 0)
