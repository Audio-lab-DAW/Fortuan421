"""Task GNM: Generate window stage 3, the Match tab. A made-up sung line (sine tones with a few harmonics, 8 bars at 120 BPM):
bars 1-4 arpeggiate Am F C G in A minor, bars 5-8 arpeggiate D G A D in D major. The Match tab must find those chords bar by bar,
the key change, and make pads, bass and a counter melody that follow; a MIDI clip works as a source too.
python3 tools/ui-tests/taskGNM.py [index.html]   (AL_CHROME=/usr/bin/google-chrome to use a local Chrome)"""
# for: task GNM
import sys,os,json
import numpy as np
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','remake'))
if os.environ.get('AL_CHROME'):
    from playwright.sync_api._generated import BrowserType
    _l=BrowserType.launch
    BrowserType.launch=lambda self,**k:_l(self,executable_path=os.environ['AL_CHROME'],**k)
from alab import AudioLab
SR=22050;spb=.5
CH=[[69,72,76],[65,69,72],[60,64,67],[67,71,74],[62,66,69],[67,71,74],[69,73,76],[62,66,69]]
x=np.zeros(int(SR*spb*32))
for bar,ch in enumerate(CH):
    seq=[ch[0],ch[1],ch[2],ch[1],ch[0],ch[2],ch[1],ch[0]]
    for k,m in enumerate(seq):
        t0=int((bar*4+k*.5)*spb*SR);n=int(.45*spb*SR);tt=np.arange(n)/SR;f=440*2**((m-69)/12)
        env=np.minimum(1,tt*80)*np.minimum(1,(n/SR-tt)*40)
        x[t0:t0+n]+=env*(np.sin(2*np.pi*f*tt)+.5*np.sin(4*np.pi*f*tt)+.25*np.sin(6*np.pi*f*tt))
x=np.round(x/np.abs(x).max()*.7,4)
al=AudioLab(sys.argv[1] if len(sys.argv)>1 else 'index.html');al.start()
al.build({'bpm':120,'tracks':[{'name':'Pads','preset':'pluck','clips':[{'start':0,'len':32,'notes':[{'p':60,'s':0,'l':1,'v':.8}]}]},
 {'name':'Piano','preset':'pluck','clips':[]}]})
R=al.run;W=al.page.wait_for_timeout;bad=[]
def ok(name,cond,info=''):
    print(('ok    ' if cond else 'FAIL  ')+name+(('  '+str(info)) if info else ''))
    if not cond:bad.append(name)
G="FT_HOOKS.generators.gnx"
R("window.__V=%s;1"%json.dumps(x.tolist()))
R("""(()=>{ensureCtx();const sr=%d,x0=window.__V,b=new AudioBuffer({length:x0.length,sampleRate:sr,numberOfChannels:1});b.getChannelData(0).set(x0);
 const id=addBuf(b),t=mkTrack('audio',null,'Vocal');t.clips.push({id:'gnmv',start:0,len:32,off:0,buf:id,dur:b.duration,name:'My vocal'});S.tracks.push(t);changed(true);return 1})()"""%SR)
R("(()=>{const t=S.tracks[0];openPR(t,t.clips[0]);ftgOpen();FTG.tab='ma';ftgPaint();return 1})()")
ok('Match tab with the vocal as source',R("!!FTG.el.querySelector('[data-tab=\"ma\"]')&&FTG.ma.src.endsWith(':gnmv')"),R("FTG.ma.src"))
for i in range(60):
    W(500)
    if R("!!"+G+".matchCur(prClip()).res"):break
res=R("(()=>{const r="+G+".matchCur(prClip()).res;return r&&{ch:r.chords.map(c=>c.r+':'+c.q),k:r.keys.map(k=>k.r+(k.minor?'m':''))}})()")
print('      found',res)
want=['9:min','5:maj','0:maj','7:maj','2:maj','7:maj','9:maj','2:maj']
hit=sum(1 for a,b in zip(res['ch'] if res else [],want) if a==b)
ok('chords per bar found (Am F C G | D G A D)',hit>=7,hit)
ok('key changes from A minor to D major',res and res['k'][0] in ('9m','0') and res['k'][-1] in ('2','11m'),res and res['k'])
txt=R("FTG.el.querySelector('[data-a=\"ma.keys\"]').textContent")
ok('keys shown per bars',txt.startswith('Bars 1'),txt)
R("FTG.ma.make='pad';1")
pad=R("(()=>{const ns="+G+".matchMake(prClip());return[0,16].map(b=>ns.filter(n=>Math.abs(n.s-b)<.05).map(n=>n.p%12).sort((a,b)=>a-b))})()")
ok('pads follow (Am7 on bar 1, D on bar 5)',set([9,0,4]).issubset(pad[0]) and set([2,6,9]).issubset(pad[1]),pad)
R("FTG.ma.make='bass';1")
bs=R("(()=>{const ns="+G+".matchMake(prClip());return[0,4,16,24].map(b=>{const n=ns.find(n=>n.s>=b&&n.s<b+4);return n?n.p%12:-1})})()")
ok('bass roots follow (A F D A)',bs==[9,5,2,9],bs)
R("FTG.ma.make='ctr';1")
ct=R("(()=>{const ns="+G+".matchMake(prClip());return{n:ns.length,bad:ns.filter(n=>n.s%2<.9).length}})()")
ok('counter melody only in the vocal\'s gaps',ct['n']>=0 and ct['bad']==0,ct)
R("FTG.ma.make='pad';S.chords=[];1")
n=R("ftgRun('ma')")
ok('Generate writes notes and the song chords',n>0 and R("S.chords.length")>=8,(n,R("S.chords.length")))
ok('one undo step',R("(()=>{undo();const a=S.chords.length,b=prClip().c.notes.length;redo();return a===0&&b===1})()"))
# MIDI source
R("""(()=>{const t=S.tracks[1];t.clips.push(mkClip({start:0,len:8,name:'Chords',notes:[{p:57,s:0,l:4,v:.8},{p:60,s:0,l:4,v:.8},{p:64,s:0,l:4,v:.8},{p:53,s:4,l:4,v:.8},{p:57,s:4,l:4,v:.8},{p:60,s:4,l:4,v:.8}]}));changed(true);return 1})()""")
R("(()=>{FTG.ma.src=S.tracks[1].id+':'+S.tracks[1].clips[0].id;ftgPaint();return 1})()");W(400)
mr=R("(()=>{const r="+G+".matchCur(prClip()).res;return r&&r.chords.slice(0,2).map(c=>c.r+':'+c.q)})()")
ok('MIDI clip as source (Am F)',mr==['9:min','5:maj'],mr)
R("FTG.ma.src=S.tracks[2].id+':gnmv';FTG.tab='ma';ftgPaint();1");W(300)
al.screenshot('/tmp/gnxshots/match.png')
ok('no page errors',not al.errors,al.errors[:3])
al.stop()
print('FAILED: '+', '.join(bad) if bad else 'all passed');sys.exit(1 if bad else 0)
