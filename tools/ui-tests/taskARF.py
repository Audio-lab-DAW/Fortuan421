"""Task ARF: the assistant's fix-it list (a mix check as tick-off items, one undo step each), reference track match (through the
Reference tracks list, at equal loudness) and the energy map of the arrangement (through the energy arc).
python3 tools/ui-tests/taskARF.py [index.html] [screenshot prefix]   (AL_CHROME=/usr/bin/google-chrome locally)"""
# for: task ARF
import sys,os,time,json
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','remake'))
if os.environ.get('AL_CHROME'):
    from playwright.sync_api._generated import BrowserType
    _l=BrowserType.launch
    BrowserType.launch=lambda self,**k:_l(self,executable_path=os.environ['AL_CHROME'],**k)
from alab import AudioLab
al=AudioLab(sys.argv[1] if len(sys.argv)>1 and sys.argv[1].endswith('.html') else 'index.html');al.start()
SHOT=next((a for a in sys.argv[1:] if not a.endswith('.html')),None)
R=al.run;bad=[]
def ok(name,cond,info=''):
    print(('ok    ' if cond else 'FAIL  ')+name+(('  '+str(info)[:300]) if info else ''))
    if not cond:bad.append(name)
def song(n):
    K=[{'p':36,'s':b,'l':.25,'v':.95} for b in range(n)]
    B=[{'p':33+(b//4%2)*5,'s':b+.5,'l':.4,'v':.9} for b in range(n)]
    P=[{'p':p,'s':s,'l':3.9,'v':.7} for s in range(0,n,4) for p in (33,45,57,60,64,69)]
    L=[{'p':72+(i%5),'s':i*.5,'l':.45,'v':.85} for i in range(n*2)]
    al.build({'bpm':124,'tracks':[{'name':'Drums','preset':'drums','clips':[{'start':0,'len':n,'notes':K}]},
     {'name':'Bass','preset':'sub','clips':[{'start':0,'len':n,'notes':B}]},
     {'name':'Pad','preset':'pad','clips':[{'start':0,'len':n,'notes':P}]},
     {'name':'Lead','preset':'saw','clips':[{'start':0,'len':n,'notes':L}]}]})
    R("S.loopRange=null;AI.msgs=[];aiOpen(true);1")
def say(t,wait=240):
    R("aiSend(%s);1"%json.dumps(t));t0=time.time()
    while R("AI.busy") and time.time()-t0<wait:al.page.wait_for_timeout(250)
    return R("AI.msgs[AI.msgs.length-1].t")
CARD="AI.msgs.filter(m=>m.arf).slice(-1)[0].arf"
ITEMS=CARD+".items.map(i=>({n:i.n,lvl:i.lvl,t:i.t,fix:i.fix,ops:i.ops,done:ARF_HOOKS.done(i)}))"
SIG="JSON.stringify([S.tracks.map(t=>[t.vol,t.trim||0,t.fx.length,t.clips.length,t.clips.map(c=>c.mute?1:0)]),(S.mfx||[]).length])"

# ---------- registry ----------
song(16)
ids=R("AIS.list.map(x=>x.id)")
ok('three skills registered ahead of the broad mixing rules','apx' in ids and ids[ids.index('apx')-3:ids.index('apx')]==['arf-fix','arf-ref','arf-nrg'],ids)
ok('AI tools listed',R("['fixit_list','fixit_apply','fixit_undo','reference_match','energy_map'].every(n=>AITOOLS.some(t=>t.name===n)&&typeof AIT[n]==='function')"))
ok('system prompt mentions the skills',R("['fixit_list','reference_match','energy_map'].every(n=>AISYS().includes(n))"))
chips=R("[...document.querySelectorAll('#aip .aiq [data-aiq]')].map(b=>b.dataset.aiq)")
ok('chat chips',all(x in chips for x in ['Fix-it list for my mix','Match my mix to a reference','Energy map of the arrangement']),chips)

# ---------- questions explain and do nothing ----------
s0=R(SIG);r0=R("NI.an.stats.renders")
for q,w in (('what is a fix-it list?','numbered items'),('how does reference matching work?','equal loudness'),('what is an energy map?','whole arrangement')):
    r=say(q);ok('question explains: '+q,isinstance(r,str) and w in r,r)
ok('questions edit nothing, analyse nothing, add no card',R(SIG)==s0 and R("AMX_HOOKS.last()")is None and R("NI.an.stats.renders")==r0 and R("AI.msgs.every(m=>!m.arf)") and R("FT_HOOKS.reference.slots().length")==0)

# ---------- fix-it list ----------
R("S.tracks.forEach(t=>{t.vol=1;t.trim=9});1");s0=R(SIG)
r=say('fix-it list')
ok('fix-it list reply',isinstance(r,str) and r.startswith('Fix-it list for bars'),r)
I=R(ITEMS)
ok('items with numbers, a move and operations',len(I)>=2 and all(i['fix'] and i['t'] for i in I) and [i['n'] for i in I]==list(range(1,len(I)+1)),[(i['n'],i['fix']) for i in I])
ok('headroom item first: one Gain move on every track',I[0]['ops'] and I[0]['ops'][0]['k']=='trim' and len(I[0]['ops'][0]['ids'])==4 and I[0]['ops'][0]['d']<0,I[0])
ok('building the list edits nothing',R(SIG)==s0)
ok('the card is drawn, the plain mix report card is dropped',R("document.querySelectorAll('#aip .arfC').length")==1 and R("document.querySelectorAll('#aip .arfI').length")==len(I) and R("!AI.msgs[AI.msgs.length-1].card"))
if SHOT:al.page.screenshot(path=SHOT+'-fix.png')
d=I[0]['ops'][0]['d'];u0=R("UNDO.length")
R("document.querySelector('#aip .arfK[data-arfk$=\":1\"]').click();1");al.page.wait_for_timeout(400)
ok('tick = applied as one undo step',R("UNDO.length")==u0+1 and R("S.tracks.every(t=>Math.abs((t.trim||0)-(9+(%s)))<.06)"%d) and R(CARD+".items[0].st")=='done',R("S.tracks.map(t=>t.trim)"))
ok('the box shows the tick',R("document.querySelector('#aip .arfK[data-arfk$=\":1\"]').getAttribute('aria-checked')")=='true')
r=say('should I fix item 2?')
ok('a question about an item applies nothing',R("UNDO.length")==u0+1 and not R(CARD+".items[1].st=='done'"),r)
r=say('fix 2')
ok('"fix 2" applies item 2 as one undo step',R("UNDO.length")==u0+2 and R(ITEMS)[1]['done'] and 'item 2' in r,r)
sig2=R("JSON.stringify(S.tracks.map(t=>t.fx.map(f=>f.p)))")
R("document.querySelector('#aip .arfK[data-arfk$=\":1\"]').click();1");al.page.wait_for_timeout(400)
ok('untick out of order restores only that item',R("S.tracks.every(t=>Math.abs((t.trim||0)-9)<.06)") and R("JSON.stringify(S.tracks.map(t=>t.fx.map(f=>f.p)))")==sig2 and not R(ITEMS)[0]['done'] and R(ITEMS)[1]['done'] and R("UNDO.length")==u0+3)
r=say('fix next')
ok('"fix next" takes the first open item',R(ITEMS)[0]['done'],r)
R("undo();aiRender();1")
ok('an undo in the app opens the item again',not R(ITEMS)[0]['done'] and R("document.querySelector('#aip .arfK[data-arfk$=\":1\"]').getAttribute('aria-checked')")=='false')
ok('"fix 9" has no item','no item 9' in say('fix 9'))
ear=R("(()=>{const c={kind:'fix',items:[{n:1,lvl:'yellow',t:'x',fix:'By ear: y',ops:[],st:'open'}]},u=UNDO.length;return ARF_HOOKS.apply(c,1,false).then(r=>[r,UNDO.length-u,ARF_HOOKS.done(c.items[0])])})()")
ok('a by-ear item ticks without an edit',ear[1]==0 and ear[2] is True,ear)
j=R("AIT.fixit_list({}).then(x=>JSON.parse(x))")
ok('fixit_list tool returns the items as JSON',isinstance(j,dict) and j.get('kind')=='fix' and len(j['items'])>=1 and 'fix' in j['items'][0],str(j)[:200])

# ---------- reference match ----------
R("S.tracks.forEach(t=>{t.trim=0;t.fx=[]});S.mfx=[];AI.msgs=[];aiRender();1")
r=say('match my mix to a reference')
ok('without a reference it asks for the file and compares nothing',isinstance(r,str) and r.startswith('Pick the reference track') and R("FT_HOOKS.reference.slots().length")==0,r)
# the mix itself as the reference: every band within 1 dB, nothing to move
R("(async()=>{const W=AMX_HOOKS.window(16),b=await renderMix(48000,W.b0,W.b1,0,false,null,false);FT_HOOKS.reference.addBuf(b,'Self');return 1})()")
r=say('match my mix to the reference "Self"')
C=R("(()=>{const c=%s;return{kind:c.kind,name:c.name,d:c.G.map(g=>g.d),dl:c.mx.lu-c.rf.lu,n:c.items.length}})()"%CARD)
ok('the mix against itself: every band within 1 dB, same loudness, no moves',C['kind']=='ref' and C['name']=='Self' and max(abs(x) for x in C['d'])<1 and abs(C['dl'])<.5 and C['n']==0,C)
# a bright, loud, wide "master" as a WAV file given to the chat
R("""(()=>{const sr=44100,n=sr*16,L=new Float32Array(n),Q=new Float32Array(n);let a=0,b=0;
for(let i=0;i<n;i++){const t=i/sr,w1=Math.random()*2-1,w2=Math.random()*2-1;a=.98*a+.02*w1;b=.98*b+.02*w2;
 const kick=Math.sin(2*Math.PI*55*t)*Math.exp(-((t*2.0667)%1)*6)*.8,mid=Math.sin(2*Math.PI*440*t)*.12+Math.sin(2*Math.PI*1500*t)*.06;
 L[i]=Math.tanh((kick+mid+(w1-a)*.22)*2.2)*.92;Q[i]=Math.tanh((kick+mid+(w2-b)*.22)*2.2)*.92}
const v=new DataView(new ArrayBuffer(44+n*4)),W=(o,s)=>{for(let i=0;i<s.length;i++)v.setUint8(o+i,s.charCodeAt(i))};W(0,'RIFF');v.setUint32(4,36+n*4,true);W(8,'WAVEfmt ');v.setUint32(16,16,true);v.setUint16(20,1,true);v.setUint16(22,2,true);
v.setUint32(24,sr,true);v.setUint32(28,sr*4,true);v.setUint16(32,4,true);v.setUint16(34,16,true);W(36,'data');v.setUint32(40,n*4,true);
for(let i=0;i<n;i++){v.setInt16(44+i*4,L[i]*32767,true);v.setInt16(46+i*4,Q[i]*32767,true)}
window.__ref=new File([v.buffer],'Club Master.wav',{type:'audio/wav'});return 1})()""")
n0=R("AI.msgs.length");R("ARF_HOOKS.refFile(window.__ref).then(()=>1)");t0=time.time()
while (R("AI.busy") or R("AI.msgs.length")==n0) and time.time()-t0<240:al.page.wait_for_timeout(250)
r=R("AI.msgs[AI.msgs.length-1].t")
ok('a file given to the chat lands in the Reference tracks list and is compared',R("FT_HOOKS.reference.slots().some(s=>s.name==='Club Master')") and isinstance(r,str) and 'Club Master' in r and r.startswith('Compared bars'),r)
ok('the reference is not switched on by loading it',R("FT_HOOKS.reference.state().act")==-1)
C=R("(()=>{const c=%s;return{g:c.G.map(g=>[g.nm,+g.d.toFixed(1)]),dl:c.mx.lu-c.rf.lu,w:c.W.map(w=>[w.m,w.r]),items:c.items.map(i=>[i.n,i.fix,i.ops,i.late||0])}})()"%CARD)
ok('nine tonal bands, the mix darker in the top and quieter',len(C['g'])==9 and C['g'][8][1]<-6 and C['g'][7][1]<-6 and C['dl']<-3,C['g'])
top=[i for i in C['items'] if i[2] and i[2][0]['k']=='shelf' and i[2][0].get('hi')]
ok('a gentle high shelf on the master is proposed (at most +2 dB)',len(top)==1 and 0<top[0][2][0]['g']<=2,top)
ok('every tonal move is capped (cuts to -3 dB, boosts to +2 dB)',all(-3<=o.get('g',0)<=2 for i in C['items'] for o in i[2] if o['k'] in('bell','shelf')))
ok('loudness comes last, as a master to the reference loudness',C['items'][-1][3]==1 and C['items'][-1][2][0]['k']=='master',C['items'][-1])
ok('the reference card has the table and the A/B button',R("!!document.querySelector('#aip .arfC .arfT')") and R("!!document.querySelector('#aip [data-arfx^=\"ab:\"]')"))
if SHOT:al.page.screenshot(path=SHOT+'-ref.png')
n=top[0][0];u0=R("UNDO.length");TK="[...document.querySelectorAll('#aip .arfK[data-arfk$=\":%d\"]')].pop().click();1"%n
R(TK);al.page.wait_for_timeout(400)
ok('ticking the shelf puts it on an assistant Pro EQ at the start of the master, one undo step',R("UNDO.length")==u0+1 and R("(()=>{const f=(S.mfx||[])[0];return!!f&&f.type==='eq'&&f.arf===1&&f.p.bands[5].on&&f.p.bands[5].g>0})()"))
R(TK);al.page.wait_for_timeout(400)
ok('unticking takes the Pro EQ away again (plain undo, it was the newest edit)',R("!(S.mfx||[]).some(f=>f.arf)") and R("UNDO.length")==u0,R("(S.mfx||[]).map(f=>f.type)"))
R("document.querySelector('#aip [data-arfx^=\"ab:\"]').click();1");al.page.wait_for_timeout(200);a1=R("FT_HOOKS.reference.state().act")
R("document.querySelector('#aip [data-arfx^=\"ab:\"]').click();1");al.page.wait_for_timeout(200);a2=R("FT_HOOKS.reference.state().act")
ok('A/B flips the Reference tracks panel to the reference and back (its loudness match)',a1>=0 and a2==-1 and R("FT_HOOKS.reference.slots()[%d].name"%a1)=='Club Master',(a1,a2))
j=R("AIT.reference_match({name:'Club'}).then(x=>JSON.parse(x))")
ok('reference_match tool returns JSON',isinstance(j,dict) and j.get('reference')=='Club Master' and len(j['tone_db_at_equal_loudness'])==9 and 'moves' in j,str(j)[:200])
ok('the energy arc lane got the reference as its comparison',R("!!NI_HOOKS.energyArc.ref&&NI_HOOKS.energyArc.ref.name")=='Club Master')

# ---------- energy map: a loop that never changes ----------
song(256)
r=say('where does the energy sag?')
ok('energy map reply',isinstance(r,str) and r.startswith('Energy map of 64 bars'),r)
I=R(ITEMS)
flat=[i for i in I if 'never changes' in i['t']]
ok('the flat song is found, with a break as the fix',len(flat)==1 and [o['k'] for o in flat[0]['ops']]==['silence','hit','hit','hit'] and flat[0]['ops'][0]['bars']==8,I and I[0])
ok('a full start and a full ending are found',any('starts at full energy' in i['t'] for i in I) and any('ends at full energy' in i['t'] for i in I),[i['t'][:40] for i in I])
ok('the map is drawn with its bars',R("document.querySelectorAll('#aip .arfG svg rect').length")>=64 and R("!!document.querySelector('#aip [data-arfx^=\"lane:\"]')"))
if SHOT:al.page.screenshot(path=SHOT+'-energy.png')
n=flat[0]['n'];b=flat[0]['ops'][0]['bar'];u0=R("UNDO.length");s0=R(SIG)
r=say('fix %d'%n)
q="(()=>{const a=%d*4,b=a+32,m=n=>S.tracks.find(t=>t.name===n).clips.filter(c=>c.start>=a-1e-6&&c.start+c.len<=b+1e-6);return{dr:m('Drums').map(c=>!!c.mute),ba:m('Bass').map(c=>!!c.mute),pad:S.tracks.find(t=>t.name==='Pad').clips.some(c=>c.mute),fx:(S.tracks.find(t=>t.inst&&t.inst.preset==='sfx')||{clips:[]}).clips.map(c=>c.name)}})()"%(b-1)
M=R(q)
ok('the break: drums and bass silent for 8 bars, pad untouched, downer, riser and impact in, one undo step',R("UNDO.length")==u0+1 and M['dr']==[True] and M['ba']==[True] and not M['pad'] and sorted(M['fx'])==['downer','impact','riser'],M)
r=say('re-check the energy map')
ok('after the fix the flat finding is gone',not any('never changes' in i['t'] for i in R(ITEMS)),[i['t'][:50] for i in R(ITEMS)])
R("undo();aiRender();1")
ok('one undo takes the break back',R(SIG)==s0)
j=R("AIT.energy_map({}).then(x=>JSON.parse(x))")
ok('energy_map tool returns JSON',isinstance(j,dict) and j.get('bars')==64 and 'sections' in j and 'findings' in j,str(j)[:200])

# ---------- energy map: an arranged song ----------
song(16)
R("aiLocal('arrange my loop')")
r=say('energy map')
c=R("(()=>{const c=%s;return{segs:c.segs.map(s=>[s.nm,s.cls]),items:c.items.map(i=>[i.lvl,i.t])}})()"%CARD)
ok('the sections of the song are used',[s[0] for s in c['segs']][:3]==['Intro','Groove','Breakdown'],c['segs'])
ok('drops read as full, breakdowns as low, the build as a build',dict(c['segs']).get('Drop')=='hi' and dict(c['segs']).get('Breakdown')=='lo' and dict(c['segs']).get('Build')=='build',c['segs'])
ok('a sound arrangement gets no warning and the build is not flagged',not any(i[0] in('red','yellow') for i in c['items']) and not any('Build' in i[1] for i in c['items']),c['items'])
# ---------- review ASR2 ----------
# the word "reference" or "energy" in a sentence that is other work starts nothing
for q in ["for reference, what is the tempo?","add more energy to this track","give the drop more energy"]:
    rr=R("(()=>{const a=ARF_HOOKS.info?1:0;let x=null;for(const sk of AIS.list.filter(s=>/^arf-/.test(s.id))){x=sk.run(%s);if(x!=null)break}return x==null?null:String(x).slice(0,80)})()"%json.dumps(q))
    ok('not ours: '+q,rr is None,rr)
# the Gain move of the fix-it list goes on every source track, also one that rests in the bars heard
song(16)
R("(()=>{const t=mkTrack('inst','keys','Late');t.clips.push(mkClip({start:64,len:4,notes:[{id:rid(),p:60,s:0,l:1,v:.8}]}));S.tracks.push(t);S.tracks.forEach(t=>{t.trim=8});S.loopRange={a:0,b:16};changed(true);return 1})()")
items=R("(async()=>{const Rr=await AMX_HOOKS.analyze({force:true}),L=ARF_HOOKS.mixItems(Rr);const g=L.items.find(i=>i.ops&&i.ops[0]&&i.ops[0].k==='trim'&&i.ops[0].ids.length>1);return{pk:Rr.bus.peak,heard:Rr.tracks.map(t=>t.name),ids:g?g.ops[0].ids.length:0,late:g?g.ops[0].ids.includes(S.tracks.find(t=>t.name==='Late').id):false,n:S.tracks.filter(t=>t.kind!=='group'&&t.kind!=='return').length}})()")
ok('headroom item: the Gain move includes the track that rests in the bars heard',items['ids']==items['n'] and items['late'] and 'Late' not in items['heard'],items)
ok('no page errors',not al.errors,al.errors[:3])
al.stop() if hasattr(al,'stop') else None
print('PASS' if not bad else 'FAIL '+str(len(bad))+': '+', '.join(bad))
sys.exit(1 if bad else 0)
