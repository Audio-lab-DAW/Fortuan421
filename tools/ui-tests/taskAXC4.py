"""Task AXC 4 (Ilja, 14 Dec 2026 17:16/17:18): clicks on the chat while a command list is open only close it, track tabs follow
the selection both ways, and Undo on an answer takes back exactly that answer's edits. python3 tools/ui-tests/taskAXC4.py [index.html]
(AL_CHROME=/usr/bin/google-chrome locally)"""
# for: task AXC4
import sys,os,json
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','remake'))
if os.environ.get('AL_CHROME'):
    from playwright.sync_api._generated import BrowserType
    _l=BrowserType.launch
    BrowserType.launch=lambda self,**k:_l(self,executable_path=os.environ['AL_CHROME'],**k)
from alab import AudioLab
al=AudioLab(sys.argv[1] if len(sys.argv)>1 else 'index.html');al.start()
bad=[]
def ok(n,c):
    print(('ok    ' if c else 'FAIL  ')+n)
    if not c:bad.append(n)
B=[{'p':33+(b//4%2)*5,'s':b+.5,'l':.4,'v':.9} for b in range(16)]
P=[{'p':p,'s':s,'l':3.9,'v':.7} for s in (0,4,8,12) for p in (57,60,64,69)]
K=[{'p':36,'s':b,'l':.25,'v':.95} for b in range(16)]
B=[{'p':33+(b//4%2)*5,'s':b+.5,'l':.4,'v':.9} for b in range(16)]
P=[{'p':p,'s':s,'l':3.9,'v':.7} for s in (0,4,8,12) for p in (57,60,64,69)]
al.build({'bpm':124,'tracks':[{'name':'Drums','preset':'drums','clips':[{'start':0,'len':16,'notes':K}]},{'name':'Bass','preset':'sub','clips':[{'start':0,'len':16,'notes':B}]},{'name':'Pad','preset':'pad','clips':[{'start':0,'len':16,'notes':P}]}]})
pg=al.page; R=al.run
pg.set_viewport_size({'width':1600,'height':950})
pg.evaluate("document.querySelectorAll('#ovNt').forEach(e=>e.remove())")
R("aiOpen(true);1"); pg.wait_for_timeout(500)
R("aiOpen(true);1"); pg.wait_for_timeout(500)
R("window.__sent=[];{const o=aiLocal;aiLocal=function(q){window.__sent.push(String(q));return o.apply(this,arguments)}};1")
pg.evaluate("AudioLab.run('aiSend(\"check my mix\");1')"); pg.wait_for_timeout(8000)
R("window.__sent.splice(0)")
# 1 click guard
for tab in ['Mix','Dynamics']:
    pg.click(f'#aip .axcTabs >> text={tab}'); pg.wait_for_timeout(300)
    L=pg.evaluate("(()=>{const r=document.querySelector('#aip .axcL').getBoundingClientRect();return [r.x,r.y]})()")
    u0=R("UNDO.length")
    pg.mouse.click(L[0]+60,L[1]-6); pg.wait_for_timeout(600)
    ok(tab+': click above the list sends nothing',R("window.__sent.length")==0 and R("UNDO.length")==u0)
    ok(tab+': the click closed the list',R("document.querySelector('#aip .axcL').hidden"))
    ok(tab+': chat not dimmed after close',not R("document.getElementById('aip').classList.contains('axcOpen')"))
# without a list open the card button still works
b=pg.query_selector('#aip .axrB')
if b:
    b.click(); pg.wait_for_timeout(3000); ok('card button runs when no list is open',len(R("window.__sent"))>0)
# 2 tabs
ids=R("S.tracks.map(t=>t.id)")
R(f"selectTrack({json.dumps(ids[1])});1"); pg.wait_for_timeout(200)
R(f"selectTrack({json.dumps(ids[2])});1"); pg.wait_for_timeout(200)
tabs=R("[...document.querySelectorAll('#aip .axcTb')].map(b=>b.dataset.id+(b.classList.contains('act')?'*':''))")
print(tabs)
ok('selecting tracks opens tabs, newest is current',str(ids[1]) in tabs and str(ids[2])+'*' in tabs)
pg.click(f'#aip .axcTb[data-id="{ids[1]}"]'); pg.wait_for_timeout(200)
ok('pressing a tab selects that track',R("selT")==ids[1])
ok('tab marked current',R(f"document.querySelector('#aip .axcTb[data-id=\"{ids[1]}\"]').classList.contains('act')"))
R("selT="+json.dumps(ids[0])+";renderFx();1"); pg.wait_for_timeout(200)
ok('direct selT change + renderFx opens a tab',R(f"!!document.querySelector('#aip .axcTb.act[data-id=\"{ids[0]}\"]')"))
R("selMaster();1"); pg.wait_for_timeout(200)
ok('master gets a current tab',R("!!document.querySelector('#aip .axcTb.act[data-id=\"__m\"]')"))
pg.click(f'#aip .axcTb[data-id="{ids[2]}"]'); pg.wait_for_timeout(200)
ok('tab goes back from master',R("selT")==ids[2])
n=R("document.querySelectorAll('#aip .axcTb').length")
pg.hover(f'#aip .axcTb[data-id="{ids[1]}"]'); pg.click(f'#aip .axcTb[data-id="{ids[1]}"] b'); pg.wait_for_timeout(200)
ok('× closes a tab without selecting',R("document.querySelectorAll('#aip .axcTb').length")==n-1 and R("selT")==ids[2])
# 3 undo
R("AI.msgs=[];aiRender();1")
g0=R("S.tracks.map(t=>t.vol).join(',')")
pg.evaluate("AudioLab.run('aiSend(\"fix gain staging\");1')"); pg.wait_for_timeout(5000)
g1=R("S.tracks.map(t=>t.vol).join(',')"); print('vol',g0,'->',g1)
pg.evaluate("AudioLab.run('aiSend(\"make the bass louder by 2 dB\");1')"); pg.wait_for_timeout(5000)
print('msgs',R("AI.msgs.map((m,i)=>i+':'+m.r+':'+(m.acts||[]).length+':'+!!m.uref)"))
first=R("AI.msgs.findIndex(m=>m.r==='a'&&m.acts&&m.acts.length)")
pg.click(f'#aip [data-aiundo="{first}"]'); pg.wait_for_timeout(500)
g2=R("S.tracks.map(t=>t.vol).join(',')")
ok('undo on the first answer restores the song before it',g2==g0)
print(R("AI.msgs.map(m=>m.t.slice(-40))"))

R("AI.msgs=[];aiRender();1")
snap="JSON.stringify(S.tracks.map(t=>[t.vol,t.pan,(t.fx||[]).length,JSON.stringify(t.fx||[]).length]))"
a=R(snap)
pg.evaluate("AudioLab.run('aiSend(\"fix gain staging\");1')"); pg.wait_for_timeout(5000)
b=R(snap)
pg.evaluate("AudioLab.run('aiSend(\"make the bass louder by 2 dB\");1')"); pg.wait_for_timeout(5000)
c=R(snap); last=R("AI.msgs.length-1")
pg.click(f'#aip [data-aiundo="{last}"]'); pg.wait_for_timeout(500)
ok('undo on the newest answer undoes only it',R(snap)==b)
first=R("AI.msgs.findIndex(m=>m.r==='a'&&m.acts&&m.acts.length)")
pg.click(f'#aip [data-aiundo="{first}"]'); pg.wait_for_timeout(500)
ok('then undo on the first restores the start',R(snap)==a)

print("FAILED: "+", ".join(bad) if bad else "all ok");sys.exit(1 if bad else 0)
