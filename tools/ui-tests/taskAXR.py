"""Task AXR: report cards after assistant actions (mix check table, applied changes per track from a before/after snapshot, writing
results, compare switches), the Amount slider 0-150 % with A/B on the newest edit, hand-edit lock, direction chips, simple mode.
python3 tools/ui-tests/taskAXR.py [index.html] [screenshot-prefix]   (AL_CHROME=/usr/bin/google-chrome locally)"""
# for: task AXR
import sys,os,json,math
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','remake'))
if os.environ.get('AL_CHROME'):
    from playwright.sync_api._generated import BrowserType
    _l=BrowserType.launch
    BrowserType.launch=lambda self,**k:_l(self,executable_path=os.environ['AL_CHROME'],**k)
from alab import AudioLab
al=AudioLab(sys.argv[1] if len(sys.argv)>1 else 'index.html');al.start()
SHOT=sys.argv[2] if len(sys.argv)>2 else None
R=al.run;pg=al.page;W=pg.wait_for_timeout;bad=[];n_ok=[0]
def ok(name,cond,info=''):
    print(('ok    ' if cond else 'FAIL  ')+name+(('  '+str(info)[:300]) if info else ''))
    if cond:n_ok[0]+=1
    else:bad.append(name)
def idle():
    for _ in range(600):
        if not R("AI.busy"):return
        W(100)
def send(q):
    R("aiSend(%s)"%json.dumps(q));idle();W(50)
def card():return R("(()=>{const m=AI.msgs[AI.msgs.length-1];return m&&m.card?JSON.parse(JSON.stringify(m.card)):null})()")
def slide(v):
    return R("(()=>{const i=document.querySelector('#aip input[data-axrs]');if(!i||i.disabled)return false;i.value=%d;i.dispatchEvent(new Event('input',{bubbles:true}));i.dispatchEvent(new Event('change',{bubbles:true}));return true})()"%v)
def at(c,A):
    if A==1:return c['a']
    if A==0:return c['b']
    if c['k']!='n' or c.get('hold'):return c['a'] if A>0 else c['b']
    b,a=c['b'],c['a']
    v=math.exp(math.log(b)+(math.log(a)-math.log(b))*A) if c.get('lg') and b>0 and a>0 else b+(a-b)*A
    if c.get('lo') is not None:v=max(c['lo'],v)
    if c.get('hi') is not None:v=min(c['hi'],v)
    return round(v,4)
def live(C):return R("(%s).map(p=>axrGet(p))"%json.dumps([c['p'] for c in C['ch']]))
def same(C,A):
    L=live(C);return all((abs(x-at(c,A))<=1e-4 if isinstance(x,(int,float)) and not isinstance(x,bool) else x==at(c,A)) for c,x in zip(C['ch'],L)),L
def shot(path,bb):
    import base64
    cdp=pg.context.new_cdp_session(pg)
    d=cdp.send('Page.captureScreenshot',{'format':'png','clip':{'x':bb[0],'y':bb[1],'width':bb[2],'height':bb[3],'scale':2}})
    open(path,'wb').write(base64.b64decode(d['data']))
def hscroll():return R("(()=>{const a=document.getElementById('aip'),m=a.querySelector('.aim');return{w:a.getBoundingClientRect().width,m:m.scrollWidth<=m.clientWidth,c:[...a.querySelectorAll('.axrC,.axrD')].every(x=>x.scrollWidth<=x.clientWidth+1)}})()")
K=[{'p':36,'s':b,'l':.25,'v':.95} for b in range(16)]
B=[{'p':33+(b//4%2)*5,'s':b+.5,'l':.4,'v':.9} for b in range(16)]
P=[{'p':p,'s':s,'l':3.9,'v':.7} for s in (0,4,8,12) for p in (57,60,64,69)]
L=[{'p':72+(i%5),'s':i*.5,'l':.45,'v':.85} for i in range(32)]
al.build({'bpm':124,'tracks':[{'name':'Drums','preset':'drums','clips':[{'start':0,'len':16,'notes':K}]},
 {'name':'Bass','preset':'sub','clips':[{'start':0,'len':16,'notes':B}]},
 {'name':'Pad','preset':'pad','clips':[{'start':0,'len':16,'notes':P}]},
 {'name':'Lead','preset':'saw','clips':[{'start':0,'len':16,'notes':L}]}]})
R("S.tracks.forEach(t=>{t.vol=1;t.trim=4});S.loopRange=null;try{UI.axsMode='advanced';UI.axsDense=true}catch(e){};aiOpen(true);AI.msgs=[];aiRender();1");W(200)
R("window.LC=()=>[...document.querySelectorAll('#aip .axrC')].pop();1")
ok('block present and on',R("typeof AXR==='object'&&AXR.on===true"))
# 1. mix check card
send('check my mix');C=card()
ok('mix check card',C and C['kind']=='mix' and not C['edit'],C and (C['kind'],[c['p'] for c in C.get('ch',[])][:5],C.get('add'),C.get('rem')))
an=R("(()=>{const r=AMX_HOOKS.last();return{t:r.tracks.map(t=>[t.name,+t.peak.toFixed(1),+t.lufs.toFixed(1),+t.crest.toFixed(1)]),bus:[+r.bus.peak.toFixed(1),+r.bus.lufs.toFixed(1)],masks:r.masks.length,fix:[...new Set(r.findings.map(f=>f.fix))]}})()")
rows=R("[...LC().querySelectorAll('.axrT tr')].slice(1).map(r=>[...r.children].map(c=>c.textContent))")
ok('table has every track plus the mix',len(rows)>=len(an['t'])+1 and rows[len(an['t'])][0]=='Mix',rows)
ok('table numbers equal the analysis',all(rows[i][0]==t[0] and abs(float(rows[i][1])-t[1])<.051 and abs(float(rows[i][2])-t[2])<.051 and abs(float(rows[i][3])-t[3])<.051 for i,t in enumerate(an['t'])),(rows,an['t']))
ok('mix row equals the bus',abs(float(rows[len(an['t'])][1])-an['bus'][0])<.051,(rows[len(an['t'])],an['bus']))
ok('hot peaks are highlighted',R("[...document.querySelectorAll('#aip .axrT td.warn,#aip .axrT td.bad')].length")>=1,R("document.querySelector('#aip .axrT').innerHTML")[:200])
fl=R("[...document.querySelectorAll('#aip .axrC .axrF .axrL span')].map(x=>x.textContent)")
ok('findings listed with masking ranges',len(fl)>=1 and (an['masks']==0 or any(' × ' in x and 'Hz' in x for x in fl)),fl)
btn=R("[...document.querySelectorAll('#aip .axrC .axrA button')].map(b=>b.textContent+'|'+(b.dataset.aiq||b.dataset.axrfix||''))")
ok('action buttons match the findings',('gain' not in an['fix'] or any(b.startswith('Fix gain staging|') for b in btn)) and ('eq' not in an['fix'] or any(b.startswith('Carve EQ space|') for b in btn)),(btn,an['fix']))
ok('Fix all only with two or more fixes',any(b.startswith('Fix all') for b in btn)==(len([x for x in ('gain','eq','balance') if x in an['fix']])>=2 and ('eq' in an['fix'])),btn)
dirs=R("[...document.querySelectorAll('#aip .aim>.axrD button')].map(b=>b.textContent)")
ok('directions under the mix check',('Master it' in dirs) and ('eq' not in an['fix'] or 'Carve EQ space' in dirs),dirs)
ok('directions are a wrapped row',R("getComputedStyle(document.querySelector('#aip .axrD')).flexWrap")=='wrap')
ok('card is solid',R("getComputedStyle(document.querySelector('#aip .axrC')).backgroundColor")=='rgb(23, 26, 34)')
ok('numbers in monospace, right aligned',R("(()=>{const c=getComputedStyle(document.querySelector('#aip .axrT td:nth-child(2)'));return c.textAlign==='right'&&/mono/i.test(c.fontFamily)})()"))
ok('bubble text stays above the card',R("(()=>{const c=document.querySelector('#aip .axrC'),b=c.previousElementSibling;return b.classList.contains('aib')&&b.textContent.startsWith('I listened to')})()"))
h=hscroll();ok('fits 380 px, no sideways scroll',h['w']<=381 and h['m'] and h['c'],h)
if SHOT:
    bb=R("(()=>{const r=document.getElementById('aip').getBoundingClientRect();return[r.x,r.y,r.width,r.height]})()")
    shot(SHOT+'-mix.png',bb)
# 2. gain staging: applied rows from the snapshot, the slider
tr0=R("S.tracks.map(t=>t.trim||0)");u0=R("UNDO.length")
send('fix gain staging');C=card()
tr1=R("S.tracks.map(t=>t.trim||0)")
ok('gain staging card',C and C['kind']=='gain' and C['slider'] and C['edit'],C and C['kind'])
ap=R("[...LC().querySelectorAll('.axrAp .axrR')].map(r=>[r.children[0].lastChild.textContent.trim(),r.children[1].textContent])")
gn=R("[...LC().querySelectorAll('.axrAp .axrR em')].map(r=>r.textContent)")
exp=['%+.1f dB'%(round((b-a)*10)/10) for a,b in zip(tr0,tr1) if abs(b-a)>1e-9]
ok('applied rows: trim per track with the real numbers',[r[1] for r in ap]==exp and all(r[0]=='trim' for r in ap),(ap,exp))
ok('grouped per track by name',gn==[n for n,a,b in zip(R("S.tracks.map(t=>t.name)"),tr0,tr1) if abs(b-a)>1e-9],gn)
for v in (0,50,150,100):
    u=R("UNDO.length");ok('slider at %d %%'%v,slide(v));s,Lv=same(C,v/100);ok('state at %d %% equals before + (after - before) x amount'%v,s,Lv)
    ok('one undo step per gesture (%d %%)'%v,R("UNDO.length")==u+1)
ok('100 % is exactly the applied state',R("S.tracks.map(t=>t.trim||0)")==tr1)
ok('output shows the amount',R("document.querySelector('#aip .axrS output').textContent")=='100 %')
slide(50);R("document.querySelector('#aip [data-axrab]').click();1");ok('A/B goes to before',same(C,0)[0] and R("document.querySelector('#aip input[data-axrs]').value")=='0')
R("document.querySelector('#aip [data-axrab]').click();1");ok('A/B comes back to the same amount',same(C,.5)[0] and R("document.querySelector('#aip input[data-axrs]').value")=='50')
slide(100)
# 3. carving: slider, steering chips, hand edit lock, Undo
fx0=R("S.tracks.map(t=>t.fx.length)")
send('carve eq space');C=card()
ok('carving card with a slider',C and C['kind']=='carve' and C['slider'],C and C['kind'])
ap=R("[...LC().querySelectorAll('.axrAp .axrR')].map(r=>r.children[0].textContent+' = '+r.children[1].textContent)")
bands=R("S.tracks.flatMap(t=>t.fx.filter(f=>f.apx&&f.type==='eq').flatMap(f=>f.p.bands.filter(b=>b.on&&b.t==='peaking'&&b.g!==0).map(b=>(b.g>0?'+':'')+b.g.toFixed(1)+' dB')))")
ok('applied rows name Pro EQ moves with their dB',len(ap)>0 and all(any(x.endswith(' = '+g) for x in ap) for g in bands) and any('Pro EQ' in x for x in ap),(ap,bands))
ok('older card is no longer live',R("document.querySelectorAll('#aip input[data-axrs]').length")==1 and R("!document.querySelector('#aip .axrC[data-axrc=\"'+(AI.msgs.length-3)+'\"] input')"))
ok('carving directions offer deeper and gentler cuts',all(x in R("[...document.querySelectorAll('#aip .axrD button')].map(b=>b.textContent)") for x in ('Deeper cuts','Gentler cuts','Master it')))
for v in (0,50,150,100):
    slide(v);ok('carving at %d %%'%v,same(C,v/100)[0])
R("[...document.querySelectorAll('#aip .axrD button')].find(b=>b.textContent==='Deeper cuts').click();1");idle();W(50)
ok('Deeper cuts chip sends the text',R("AI.msgs[AI.msgs.length-2].t")=='Deeper cuts')
ok('Deeper cuts = 150 %',same(C,1.5)[0] and R("document.querySelector('#aip input[data-axrs]').value")=='150')
send('gentler cuts');ok('gentler cuts = 50 %',same(C,.5)[0])
if SHOT:
    R("(()=>{const c=document.querySelector('#aip .axrC[data-axrc=\"'+AI.msgs.findIndex(m=>m.card&&m.card.seq===%d)+'\"]');c.previousElementSibling.scrollIntoView({block:'start'});return 1})()"%C['seq']);W(150)
    bb=R("(()=>{const r=document.getElementById('aip').getBoundingClientRect();return[r.x,r.y,r.width,r.height]})()")
    shot(SHOT+'-carve.png',bb)
# hand edit
p0=C['ch'][[i for i,c in enumerate(C['ch']) if c['k']=='n'][0]]['p']
R("(()=>{const r=axrRes(%s);r.o[r.k]=r.o[r.k]+7;aiRender();return 1})()"%json.dumps(p0))
ok('a hand edit disables the slider',R("document.querySelector('#aip input[data-axrs]').disabled") and 'Edited by hand' in R("document.querySelector('#aip .axrC[data-axrc=\"'+AI.msgs.findIndex(m=>m.card&&m.card.seq===%d)+'\"]').innerText"%C['seq']))
v0=R("axrGet(%s)"%json.dumps(p0));slide(100);ok('the disabled slider does not overwrite',R("axrGet(%s)"%json.dumps(p0))==v0)
R("(()=>{const r=axrRes(%s);r.o[r.k]=r.o[r.k]-7;aiRender();return 1})()"%json.dumps(p0))
ok('back to the card values: slider on again',not R("document.querySelector('#aip input[data-axrs]').disabled"))
# Undo on the card takes back the gestures and the carving
i=R("AI.msgs.findIndex(m=>m.card&&m.card.seq===%d)"%C['seq'])
R("document.querySelector('#aip [data-aiundo=\"%d\"]').click();1"%i);W(100)
ok('Undo restores the song before the carving',R("S.tracks.map(t=>t.fx.length)")==fx0 and R("S.tracks.map(t=>t.trim||0)")==tr1,R("S.tracks.map(t=>t.fx.length)"))
ok('undone card has no slider',R("document.querySelectorAll('#aip input[data-axrs]').length")==0 and 'undone' in R("document.querySelector('#aip .axrC[data-axrc=\"%d\"] .axrH').innerText"%i))
# 4. drums
send('write house drums');C=card()
ok('drums card',C and C['kind']=='drums' and C['w']['t']=='House drums',C and C.get('w'))
wr=dict(R("[...LC().querySelectorAll('.axrW .axrR')].map(r=>[r.children[0].textContent,r.children[1].textContent])"))
ok('drums card numbers from the state',wr.get('Bars')==str(int(R("(()=>{const L=APX.lastDr,t=S.tracks.find(x=>x.id===L.tid);return t.clips.find(c=>c.id===L.cid).len/4})()")))and wr.get('Swing')=='56 %',wr)
ok('no slider for written notes',R("LC().querySelectorAll('input[data-axrs]').length")==0)
dirs=R("[...document.querySelectorAll('#aip .axrD button')].map(b=>b.textContent+'|'+b.dataset.aiq)")
ok('drum directions',any(d.startswith('Another variation|') for d in dirs) and any(d.startswith('More swing (62 %)|') for d in dirs) and any(d.startswith('No fills|') for d in dirs),dirs)
R("[...document.querySelectorAll('#aip .axrD button')].find(b=>b.textContent.startsWith('More swing')).click();1");idle();W(50);C=card()
ok('More swing writes the same genre with more swing',C and C['kind']=='drums' and C['dr']['sw']==62 and C['dr']['g']=='house',C and C.get('dr'))
R("[...document.querySelectorAll('#aip .axrD button')].find(b=>b.textContent==='Another variation').click();1");idle();W(50);C=card()
ok('Another variation is understood',C and C['kind']=='drums' and 'Take' in dict(C['w']['rows']) and dict(C['w']['rows'])['Take']=='2',C and C.get('w'))
# 5. chords and a melody over them
send('write chords for 4 bars');C=card()
ch=R("(()=>{const L=ACM.last,t=S.tracks.find(x=>x.id===L.tid),c=t.clips.find(x=>x.id===L.cid);return S.chords.filter(x=>x.b>=c.start-1e-6&&x.b<c.start+c.len-1e-6).map(x=>acmNN(x.r))})()")
ok('chords card names the chords and key',C and C['kind']=='chords' and dict(C['w']['rows'])['Chords'].split(' ')[0].startswith(ch[0]) and dict(C['w']['rows'])['Key']!='',C and C.get('w'))
dirs=R("[...document.querySelectorAll('#aip .axrD button')].map(b=>b.textContent)")
ok('chord directions',all(x in dirs for x in ('Add a melody over the chords','Add a bass line','Another progression')),dirs)
R("[...document.querySelectorAll('#aip .axrD button')].find(b=>b.textContent==='Add a melody over the chords').click();1");idle();W(50);C=card()
ok('melody card after the chip',C and C['kind']=='melody' and int(dict(C['w']['rows'])['Notes'])>0,C and C.get('w'))
# 6. sidechain compare set
send('sidechain the bass to the drums');C=card()
ok('compare card',C and C['kind']=='compare',(C and C['kind'],R("AI.msgs[AI.msgs.length-1].t")))
sv=R("[...LC().querySelectorAll('.axrCmp button')].map(b=>b.dataset.axrv)");src=R("[...document.querySelectorAll('#aip .aiq .asgB')].map(b=>b.dataset.asg)")
ok('switches mirror the compare buttons',sv==src and len(sv)>=3,(sv,src))
if len(sv)>=2:
    R("LC().querySelector('.axrCmp button[data-axrv=\"p1\"]').click();1");W(100)
    ok('a switch clicks the source button',R("(S.cmp||[]).find(c=>c.id===ASG.last).cur")==1)
ok('keep this one offered',R("[...document.querySelectorAll('#aip .axrCmp button')].some(b=>b.textContent.startsWith('Keep this one'))"))
# 7. re-render persistence, simple mode
n=R("AI.msgs.filter(m=>m.card&&m.card.kind!=='steer').length");R("aiRender();aiRender();1")
ok('cards are not squeezed',R("[...document.querySelectorAll('#aip .axrC')].every(x=>x.getBoundingClientRect().height>=x.scrollHeight-1&&x.scrollHeight>30)"))
ok('cards survive re-renders',R("document.querySelectorAll('#aip .axrC').length")==n and R("document.querySelectorAll('#aip .axrD').length")==1,n)
send('check my mix')
if SHOT:
    pass
R("UI.axsMode='simple';aiRender();1")
ok('simple mode: no tables, plain sentences',R("document.querySelectorAll('#aip .axrT').length")==0 and R("document.querySelectorAll('#aip .axrC .axrP').length")>=n)
ok('simple mode: at most three direction chips',R("document.querySelectorAll('#aip .axrD button').length")<=3)
R("UI.axsMode='advanced';aiRender();1")
send('fix gain staging')
if SHOT:
    bb=R("(()=>{const r=document.getElementById('aip').getBoundingClientRect();return[r.x,r.y,r.width,r.height]})()")
    shot(SHOT+'-applied.png',bb)
h=hscroll();ok('still no sideways scroll',h['m'] and h['c'],h)
# 8. the model path: a tool call inside a sampled turn gets the same card
tr0=R("S.tracks.map(t=>t.trim||0)")
R("AI.sample=async(h,o)=>{const t=o.tools.find(x=>x.name==='fix_gain_staging');const r=await t.execute({target_peak_db:-10});return{text:'Trimmed: '+r}};1")
send('please gain stage to -10');C=card();R("AI.sample=null;1")
ok('model tool call gets an applied card',C and C['kind']=='gain' and C['slider'] and same(C,1)[0],C and C['kind'])
ok('model card numbers are the real trims',all(abs((c['a']-c['b'])-(b-a))<1e-6 for c,a,b in zip(C['ch'],tr0,R("S.tracks.map(t=>t.trim||0)"))) if C else False)
# 9. Clear
R("document.querySelector('#aip [data-aiclr]').click();1");W(100)
ok('Clear removes the cards',R("document.querySelectorAll('#aip .axrC,#aip .axrD').length")==0)
ok('no page errors',not al.errors,al.errors)
print('%d ok, %d failed'%(n_ok[0],len(bad)))
al.stop() if hasattr(al,'stop') else None
sys.exit(1 if bad else 0)
