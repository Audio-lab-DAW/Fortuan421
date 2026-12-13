"""Task GNX: Generate window stage 1 (presets by genre and instrument, longer Length, swing/humanize/chance/rolls, full kit,
bass that follows the chords, hook-shaped melodies, Play preview that puts the old notes back, Transform additions).
python3 tools/ui-tests/taskGNX.py [index.html]   (AL_CHROME=/usr/bin/google-chrome to use a local Chrome)"""
# for: task GNX
import sys,os
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','remake'))
if os.environ.get('AL_CHROME'):
    from playwright.sync_api._generated import BrowserType
    _l=BrowserType.launch
    BrowserType.launch=lambda self,**k:_l(self,executable_path=os.environ['AL_CHROME'],**k)
from alab import AudioLab
al=AudioLab(sys.argv[1] if len(sys.argv)>1 else 'index.html');al.start()
al.build({'bpm':124,'tracks':[{'name':'Drums','preset':'drums','clips':[{'start':0,'len':8,'notes':[{'p':36,'s':0,'l':.25,'v':.8}]}]},
 {'name':'Bass','preset':'bass','clips':[{'start':0,'len':8,'notes':[{'p':40,'s':0,'l':1,'v':.8}]}]},
 {'name':'Lead','preset':'pluck','clips':[{'start':0,'len':16,'notes':[]}]}]})
R=al.run;W=al.page.wait_for_timeout;bad=[]
def ok(name,cond,info=''):
    print(('ok    ' if cond else 'FAIL  ')+name+(('  '+str(info)) if info else ''))
    if not cond:bad.append(name)
def open_clip(i):R("(()=>{const t=S.tracks[%d];openPR(t,t.clips[0]);return 1})()"%i);W(300)
G="FT_HOOKS.generators.gnx"
ok('hook in place',R("typeof FT_HOOKS.generators.gnx==='object'"))
open_clip(0);R("ftgOpen();1");W(200)
ok('new window with presets',R("!!FTG.el&&FTG.el._gnx&&!!FTG.el.querySelector('[data-a=\"g.genre\"]')&&FTG.el.querySelectorAll('[data-a=\"g.genre\"] option').length===11"))
# full kit on the drum track
R("(()=>{const e=FTG.el,g=e.querySelector('[data-a=\"g.genre\"]'),r=e.querySelector('[data-a=\"g.role\"]');g.value='House';g.dispatchEvent(new Event('change',{bubbles:true}));r.value='kit';r.dispatchEvent(new Event('change',{bubbles:true}));return 1})()")
ok('kit shows five layers',R("FTG.el.querySelectorAll('.gnxk [data-layer]').length===5"))
n=R("ftgRun('eu')")
pits=R("[...new Set(prClip().c.notes.map(n=>n.p))].sort((a,b)=>a-b)")
ok('full kit writes kick, snare, hats, open hat and perc pads',n>20 and len(pits)>=4,(n,pits))
ok('kick on every beat',R("prClip().c.notes.filter(n=>n.p===36&&Math.min(n.s%1,1-n.s%1)<.02).length")==8)
ok('one undo step',R("(()=>{const k=prClip().c.notes.length;undo();const b=prClip().c.notes.length;redo();return k>1&&b===1})()"))
# swing + humanize + chance + rolls reach the notes
R("(()=>{GNX.role='hats';"+G+".preset();Object.assign(FTG.eu,{swing:66,hum:0,prob:100,rat:0,tie:false});return 1})()")
sw=R("(()=>{const o=prClip();const ns="+G+".make('eu',o);const off=ns.filter(n=>Math.abs((n.s/.25)%2-1)<.6);return off.length?Math.round((off[0].s%.5)*1000)/1000:-1})()")
ok('swing 66% moves odd 16ths a third of a step',abs(sw-(.25+.25/3))<.01,sw)
ch=R("(()=>{Object.assign(FTG.eu,{swing:50,prob:50,seed:3});const a="+G+".make('eu',prClip()).length;FTG.eu.prob=100;const b="+G+".make('eu',prClip()).length;return[a,b]})()")
ok('chance drops hits',ch[0]<ch[1],ch)
ro=R("(()=>{Object.assign(FTG.eu,{rat:60,seed:5});const a="+G+".make('eu',prClip()).length;FTG.eu.rat=0;const b="+G+".make('eu',prClip()).length;return[a,b]})()")
ok('rolls add hits',ro[0]>ro[1],ro)
# length range: 5% of a step to 4 bars, hold
ok('length slider spans 5% of a step to 4 bars',R(G+".lenFrom(0,.25)===.05&&Math.abs("+G+".lenFrom(1000,.25)*.25-16)<1e-6"))
ok('length text',R(G+".lenTxt(.5,.25)==='50% of a step'&&"+G+".lenTxt(64,.25)==='4 bars'"),R(G+".lenTxt(64,.25)"))
# bass follows the genre chords in A minor: Am7 Fmaj7 C G
open_clip(1)
R("(()=>{GNX.g='House';GNX.role='sub';"+G+".preset();FTG.eu.mode='rep';return 1})()")
roots=R("(()=>{const ns="+G+".make('eu',prClip());return[0,1].map(b=>{const n=ns.find(n=>n.s>=b*4&&n.s<b*4+4);return n?n.p%12:-1})})()")
ok('sub bass follows Am then F',roots==[9,5],roots)
held=R("(()=>{GNX.role='b808';"+G+".preset();const ns="+G+".make('eu',prClip());return ns.length>1&&Math.abs(ns[0].s+ns[0].l-ns[1].s)<.01})()")
ok('808 holds until the next hit',held)
# song chord track wins over the genre
cr=R("(()=>{S.chords=[{b:0,l:8,r:2,q:'min'}];GNX.role='sub';"+G+".preset();const ns="+G+".make('eu',prClip());S.chords=[];return ns[0].p%12})()")
ok('chord track wins',cr==2,cr)
# melody: hook shape, chord notes on beats, phrase end on the home note
open_clip(2)
R("(()=>{GNX.role='lead';"+G+".preset();FTG.me.seed=11;return 1})()")
me=R("(()=>{const ns="+G+".make('me',prClip()),last=ns[ns.length-1];const beats=ns.filter(n=>Math.abs(n.s%1)<1e-6);let inC=0;for(const n of beats){const c="+G+".chordAt(prClip().c,n.s);if(c.pcs.includes(n.p%12))inC++}return{n:ns.length,end:last.p%12,beats:beats.length,inC,mono:ns.every((n,i)=>!ns[i+1]||n.s+n.l<=ns[i+1].s+1e-6)}})()")
ok('melody ends on a chord note of the last bar (G)',me['end'] in (7,11,2),me)
ok('melody beat notes are chord notes',me['beats']>0 and me['inC']==me['beats'],me)
ok('melody does not overlap itself',me['mono'],me)
rep=R("(()=>{FTG.me.form='AAAA';FTG.me.fol=false;const ns="+G+".make('me',prClip());const b0=ns.filter(n=>n.s<4).map(n=>n.s),b1=ns.filter(n=>n.s>=4&&n.s<8).map(n=>+(n.s-4).toFixed(3));FTG.me.form='AABA';FTG.me.fol=true;return JSON.stringify(b0)===JSON.stringify(b1)})()")
ok('A A repeats the bar rhythm',rep)
# preview puts old notes back
R("prClip().c.notes=[{p:60,s:0,l:1,v:.8}];1")
R("FTG.tab='me';FT_HOOKS.generators.gnx.prevOn();1");W(300)
ok('preview plays and writes into the clip',R("play.on&&prClip().c.notes.length>3&&S.loop"))
R("FTG.me.dens=20;FTG.el.querySelector('[data-a=\"me.dens\"]').dispatchEvent(new Event('change',{bubbles:true}));1");W(250)
R("ftgClose();1");W(200)
ok('closing puts the old notes back and stops',R("!play.on&&prClip().c.notes.length===1&&prClip().c.notes[0].p===60"))
R("ftgOpen();FTG.tab='me';FT_HOOKS.generators.gnx.prevOn();1");W(200)
R("ftgRun('me');1");W(100)
ok('Generate keeps the preview as one undo step',R("(()=>{const k=prClip().c.notes.length;undo();const b=prClip().c.notes.length;redo();return k>3&&b===1})()"))
# transform additions
fit=R("(()=>{const c=prClip().c;c.notes=[{p:61,s:0,l:1,v:.8,sel:true},{p:66,s:1,l:1,v:.8,sel:true}];"+G+".transform('fit');return c.notes.map(n=>n.p%12)})()")
ok('fit to scale (A minor)',all(p in (9,11,0,2,4,5,7) for p in fit),fit)
R("ftgOpen();FTG.tab='eu';GNX.role='kit';"+G+".preset();ftgPaint();1");W(200)
al.screenshot('/tmp/gnxshots/kit.png')
R("FTG.tab='me';GNX.role='lead';"+G+".preset();ftgPaint();1");W(150)
al.screenshot('/tmp/gnxshots/melody.png')
# off switch
R("ftgClose();UI.gnxX=false;ftgOpen();1");W(200)
ok('off switch gives the old window back',R("!!FTG.el&&!FTG.el._gnx&&!!FTG.el.querySelector('[data-a=\"goeu\"]')"))
R("ftgClose();UI.gnxX=true;1")
ok('no page errors',not al.errors,al.errors[:3])
al.stop()
print('FAILED: '+', '.join(bad) if bad else 'all passed');sys.exit(1 if bad else 0)
