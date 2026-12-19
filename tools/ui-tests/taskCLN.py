"""Task CLN: chord lane on the timeline, follow mode (chords / bass / arp / fit), chord detection, Push pads hook.
python3 tools/ui-tests/taskCLN.py [index.html]   (AL_CHROME=/usr/bin/google-chrome locally)"""
# for: task CLN
import sys,os
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','remake'))
if os.environ.get('AL_CHROME'):
    from playwright.sync_api._generated import BrowserType
    _l=BrowserType.launch
    BrowserType.launch=lambda self,**k:_l(self,executable_path=os.environ['AL_CHROME'],**k)
from alab import AudioLab
al=AudioLab(sys.argv[1] if len(sys.argv)>1 else 'index.html');al.start()
al.build({'bpm':120,'tracks':[{'name':'Lead','preset':'saw','clips':[{'start':0,'len':16,'notes':[{'p':61,'s':0,'l':1,'v':.8},{'p':66,'s':4,'l':1,'v':.8},{'p':63,'s':8.5,'l':.5,'v':.8},{'p':70,'s':12,'l':2,'v':.8}]}]}]})
R=al.run;bad=[]
def ok(name,cond,info=''):
    print(('ok    ' if cond else 'FAIL  ')+name+(('  '+str(info)) if info else ''))
    if not cond:bad.append(name)
ok('hook in place',R("typeof CLN_HOOKS==='object'&&CLN_HOOKS.height()===0"))
R("UI.clnShow=undefined;CLN_HOOKS.fill(0,[{r:0,q:'maj'},{r:7,q:'maj'},{r:9,q:'min'},{r:5,q:'maj'}],'Pop');1")
ok('fill writes one chord per bar',R("S.chords.length===8&&S.chords[1].r===7&&S.chords[2].q==='min'&&S.chords[3].b===12"),R("JSON.stringify(S.chords.slice(0,4))"))
ok('lane shows when there are chords and moves the tracks down',R("CLN_HOOKS.height()===30&&TMPH()>=30"))
R("dirty=true;drawArr();1")
ok('lane draws without errors',len(al.errors)==0,al.errors[:2])
# place: a chord dropped over others cuts them
pl=R("JSON.stringify(CLN_HOOKS.place([{b:0,l:4,r:0,q:'maj'},{b:4,l:4,r:7,q:'maj'}],{b:2,l:4,r:2,q:'min'}).map(x=>[x.b,x.l,x.r]))")
ok('placing a chord cuts what it covers',pl=='[[0,2,0],[2,4,2],[6,2,7]]',pl)
# follow: chords
R("(()=>{const t=mkTrack('inst','keys','Pads');S.tracks.push(t);CLN_HOOKS.setMode(t,'chords');})();1")
c=R("(()=>{const t=S.tracks.find(x=>x.name==='Pads'),c=t.clips.find(x=>x.clnG);return c?{n:c.notes.length,s:c.start,len:c.len,lo:Math.min(...c.notes.map(n=>n.p)),hi:Math.max(...c.notes.map(n=>n.p))}:null})()")
ok('chords follow clip spans the lane',c and c['s']==0 and c['len']==32 and c['n']>=8*4*3 and 48<=c['lo'] and c['hi']<=84,c)
fit=R("(()=>{const t=S.tracks.find(x=>x.name==='Pads'),c=t.clips.find(x=>x.clnG);return c.notes.every(n=>ftcAt(c.start+n.s).pcs.includes(n.p%12))})()")
ok('every chord note belongs to its chord',fit)
mv=R("(()=>{const V=[];let p=null;for(const c of S.chords.slice(0,4)){p=CLN_HOOKS.voice(c,p,4,true);V.push(p)}let m=0;for(let i=1;i<V.length;i++)for(const x of V[i])m=Math.max(m,Math.min(...V[i-1].map(q=>Math.abs(x-q))));return m})()")
ok('voice leading moves notes at most 4 semitones',mv<=4,mv)
# rhythm change rewrites
n1=R("S.tracks.find(x=>x.name==='Pads').clips.find(x=>x.clnG).notes.length")
R("(()=>{const t=S.tracks.find(x=>x.name==='Pads');t.chf.r='8th';changed(false)})();1")
n2=R("S.tracks.find(x=>x.name==='Pads').clips.find(x=>x.clnG).notes.length")
ok('eighth pulse writes twice the quarter notes',n2==2*n1,(n1,n2))
# chord edit flows to the follow clip, undo restores
R("(()=>{pushUndo();S.chords[0].r=2;S.chords[0].q='min';changed(false)})();1")
ok('changing a chord rewrites the follow clip',R("(()=>{const c=S.tracks.find(x=>x.name==='Pads').clips.find(x=>x.clnG);return c.notes.filter(n=>n.s<4).every(n=>[2,5,9].includes(n.p%12))})()"))
R("undo();1")
ok('undo brings the chord and the notes back',R("(()=>{const c=S.tracks.find(x=>x.name==='Pads').clips.find(x=>x.clnG);return S.chords[0].r===0&&c.notes.filter(n=>n.s<4).every(n=>[0,4,7].includes(n.p%12))})()"))
# bass and arp
R("(()=>{for(const[m,n,o]of[['bass','Bass',{b:'walk'}],['arp','Arp',{ad:'ud',ar:.25,ao:2}]]){const t=mkTrack('inst','keys',n);S.tracks.push(t);t.chf=Object.assign({m},o);}changed(true)})();1")
b=R("(()=>{const c=S.tracks.find(x=>x.name==='Bass').clips.find(x=>x.clnG);return{n:c.notes.length,hi:Math.max(...c.notes.map(n=>n.p)),r0:c.notes[0].p%12}})()")
ok('walking bass: 4 notes a bar, low, starts on the root',b['n']==32 and b['hi']<=52 and b['r0']==0,b)
a=R("(()=>{const c=S.tracks.find(x=>x.name==='Arp').clips.find(x=>x.clnG);return{n:c.notes.length,ok:c.notes.every(n=>ftcAt(c.start+n.s).pcs.includes(n.p%12))}})()")
ok('arp: 16ths over 8 bars, chord notes only',a['n']==128 and a['ok'],a)
# fit
R("(()=>{const t=S.tracks.find(x=>x.name==='Lead');CLN_HOOKS.setMode(t,'fit');t.chf.fs='tones';changed(false)})();1")
f=R("(()=>{const c=S.tracks.find(x=>x.name==='Lead').clips[0];return{now:c.notes.map(n=>n.p),src:c.clnS.map(n=>n.p),ok:c.notes.every(n=>ftcAt(c.start+n.s).pcs.includes(n.p%12))}})()")
ok('fit moves notes onto chord notes and keeps the originals',f['ok'] and f['src']==[61,66,63,70],f)
R("CLN_HOOKS.setMode(S.tracks.find(x=>x.name==='Lead'),'');1")
ok('fit off brings the notes back',R("S.tracks.find(x=>x.name==='Lead').clips[0].notes.map(n=>n.p).join()")=='61,66,63,70')
# hand edit pauses
R("(()=>{const c=S.tracks.find(x=>x.name==='Bass').clips.find(x=>x.clnG);pushUndo();c.notes[0].p+=1;changed(false)})();1")
ok('hand edit pauses the follow track',R("(()=>{const t=S.tracks.find(x=>x.name==='Bass');return!!t.chf.p&&!t.clips.some(c=>c.clnG)&&t.clips.length===1})()"))
# detect from a MIDI clip
R("(()=>{const t=mkTrack('inst','keys','Src');t.clips.push(mkClip({start:64,len:8,name:'src',notes:[{p:57,s:0,l:4,v:.8},{p:60,s:0,l:4,v:.8},{p:64,s:0,l:4,v:.8},{p:53,s:4,l:4,v:.8},{p:57,s:4,l:4,v:.8},{p:60,s:4,l:4,v:.8}]}));S.tracks.push(t);window._src=t})();1")
R("CLN_HOOKS.detect(window._src,window._src.clips[0])")
al.page.wait_for_timeout(300)
d=R("JSON.stringify(S.chords.filter(x=>x.b>=64).map(x=>FTC.NN[x.r]+x.q))")
ok('detect writes the chords it hears',d=='["Amin","Fmaj"]',d)
# Push hook
ok('Push melody pads follow the lane while playing',R("(()=>{if(typeof cmbHarm!=='function')return true;const was=play.on;play.on=true;try{const h=cmbHarm(),x=ftcAt(curDisp());return!!x&&h.r===x.r&&ftcPcs({r:h.r,q:h.q==='m7'?'min7':h.q==='7'?'dom7':h.q})[1]===x.pcs[1]}finally{play.on=was}})()"))
# save and reopen keeps everything
R("(()=>{window._sv=JSON.stringify(S)})();1")
ok('song with follow tracks saves',R("JSON.parse(window._sv).tracks.some(t=>t.chf&&t.chf.m==='chords')"))
# off switch
ok('off switch hides the lane',R("(()=>{UI.clnX=false;const h=CLN_HOOKS.height();UI.clnX=true;return h===0})()"))
ok('no page errors',len(al.errors)==0,al.errors[:3])
al.stop()
print('FAILED: '+', '.join(bad) if bad else 'all ok');sys.exit(1 if bad else 0)
