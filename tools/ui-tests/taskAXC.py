"""Task AXC: the assistant chat as a console (welcome with the song's status card, five solid command tabs built from the hidden
.aiq chips, the / palette, the Teach toggle, the A/B row, engineer persona). python3 tools/ui-tests/taskAXC.py [index.html] [shot.png]
(AL_CHROME=/usr/bin/google-chrome locally)"""
# for: task AXC
import sys,os
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','remake'))
if os.environ.get('AL_CHROME'):
    from playwright.sync_api._generated import BrowserType
    _l=BrowserType.launch
    BrowserType.launch=lambda self,**k:_l(self,executable_path=os.environ['AL_CHROME'],**k)
from alab import AudioLab
al=AudioLab(sys.argv[1] if len(sys.argv)>1 else 'index.html');al.start()
R=al.run;pg=al.page;W=pg.wait_for_timeout;bad=[]
def ok(name,cond,info=''):
    print(('ok    ' if cond else 'FAIL  ')+name+(('  '+str(info)[:300]) if info else ''))
    if not cond:bad.append(name)
def idle():
    for _ in range(300):
        if not R("AI.busy"):return
        W(100)
# 1. empty project: welcome and card without an analysis
R("AMX.res=null;aiOpen(true);AI.msgs=[];aiRender();1");W(300)
wl=R("(()=>{const x=document.querySelector('#aip .aim>.aiw');return x?x.innerText:''})()")
ok('welcome title kept','Hi, I’m axolotl.' in wl,wl)
ok('welcome is technical','gain structure, masking, dynamics, loudness' in wl,wl)
ok('card without analysis offers a mix check','THIS SONG' in wl and 'Mix check: not run' in wl and R("!!document.querySelector('#aip .axcS [data-axcq=\"Check my mix\"]')"),wl)
ok('welcome left aligned',R("getComputedStyle(document.querySelector('#aip .aim>.aiw')).textAlign")in('left','start'))
ok('old pill row hidden, console shown',R("getComputedStyle(document.querySelector('#aip .aiq')).display==='none'&&!!document.querySelector('#aip>.axcB .axcTabs')"))
ok('placeholder',R("document.querySelector('#aip textarea').placeholder")=='Ask, or type / for commands')
ok('button title',R("document.getElementById('bAI').title").startswith('Axolotl, the assistant: mix check, gain staging'))
# 2. a 4-track song
K=[{'p':36,'s':b,'l':.25,'v':.95} for b in range(16)]
B=[{'p':33+(b//4%2)*5,'s':b+.5,'l':.4,'v':.9} for b in range(16)]
P=[{'p':p,'s':s,'l':3.9,'v':.7} for s in (0,4,8,12) for p in (57,60,64,69)]
L=[{'p':72+(i%5),'s':i*.5,'l':.45,'v':.85} for i in range(32)]
al.build({'bpm':124,'tracks':[{'name':'Drums','preset':'drums','clips':[{'start':0,'len':16,'notes':K}]},
 {'name':'Bass','preset':'sub','clips':[{'start':0,'len':16,'notes':B}]},
 {'name':'Pad','preset':'pad','clips':[{'start':0,'len':16,'notes':P}]},
 {'name':'Lead','preset':'saw','clips':[{'start':0,'len':16,'notes':L}]}]})
R("S.tracks.forEach(t=>t.vol=1);selT=S.tracks[1].id;AMX.res=null;aiOpen(true);AI.msgs=[];aiRender();1");W(200)
wl=R("document.querySelector('#aip .aiw').innerText")
ok('card: tempo, tracks, selected, loop','124 BPM' in wl and 'Tracks' in wl and 'Bass' in wl and 'Loop' in wl,wl)
# 3. tabs and lists
tabs=R("[...document.querySelectorAll('#aip .axcTabs button')].map(b=>b.textContent)")
ok('five tabs',tabs==['Mix','Dynamics','Write','Arrange','Sound'],tabs)
ok('tab row fits without scrolling',R("(()=>{const t=document.querySelector('#aip .axcT'),r=t.getBoundingClientRect(),p=document.getElementById('aip').getBoundingClientRect();return t.scrollWidth<=t.clientWidth&&r.right<=p.right&&[...t.querySelectorAll('button')].every(b=>b.scrollWidth<=b.clientWidth+1)})()"))
ok('teach toggle at the end of the tab row',R("!!document.querySelector('#aip .axcT>.axcTe')"))
per={}
for t in tabs:
    pg.click('#aip .axcTabs button[data-axct="%s"]'%t);W(80)
    per[t]=R("[...document.querySelectorAll('#aip .axcL:not([hidden]) button[data-axc]')].map(b=>b.querySelector('b').textContent+' / '+b.querySelector('small').textContent)")
    ok('tab %s lists commands with a sub-line'%t,len(per[t])>=3 and all(' / ' in x and len(x.split(' / ')[1])>8 for x in per[t]),per[t])
ok('gain staging is in Mix with its real target',any('Fix gain staging / ' in x and '-6 dBFS' in x for x in per['Mix']),per['Mix'])
ok('list is solid',R("(()=>{const c=getComputedStyle(document.querySelector('#aip .axcL')).backgroundColor;return c==='rgb(23, 26, 34)'})()"))
pg.click('#aip .axcTabs button[data-axct="Sound"]');W(80)
ok('clicking the open tab closes it',R("document.querySelector('#aip .axcL').hidden"))
def reach():
    return R("(()=>{const src=[...document.querySelectorAll('#aip .aiq button[data-aiq]')].filter(b=>!b.matches('.aisT,.asgB')).map(b=>b.dataset.aiq),have=AXC.cmds.map(c=>c.src).filter(Boolean);return{src:src.length,miss:src.filter(x=>!have.includes(x)),items:AXC.cmds.length}})()")
rr=reach();ok('every source chip is reachable',rr['src']>=15 and not rr['miss'],rr)
alls=sum(len(v) for v in per.values());ok('tab items = source chips + own commands',alls==rr['items'],(alls,rr))
# unknown skill lands in the last tab
R("AIS.add({id:'zzt',title:'Test skill',chips:()=>['Frobnicate the widget']});document.querySelector('#aip .aiq').dataset.ais='';aisChips();1")
ok('an unclassified chip goes to the last tab',R("AXC.cmds.some(c=>c.t==='Frobnicate the widget'&&c.g==='Sound'&&c.s==='Test skill')"))
R("AIS.list=AIS.list.filter(x=>x.id!=='zzt');document.querySelector('#aip .aiq').dataset.ais='';aisChips();1")
# 4. a click sends the command
pg.click('#aip .axcTabs button[data-axct="Arrange"]');W(80)
pg.click('#aip .axcL button:has-text("Add a riser into the next section")');W(200);idle()
ok('a click sends the command',R("(AI.msgs.find(m=>m.r==='u')||{}).t")=='Add a riser into the next section',R("AI.msgs.map(m=>m.t)"))
ok('list closes after running',R("document.querySelector('#aip .axcL').hidden"))
# 5. the card with a cached analysis
r=R("aiLocal('check my mix')");ok('mix check ran',isinstance(r,str) and r.startswith('I listened to'),r[:120])
R("AI.msgs=[];aiRender();1");W(100)
wl=R("document.querySelector('#aip .aiw').innerText")
ok('card shows master loudness and peak','LUFS' in wl and 'dBFS' in wl and 'Mix check' in wl and 'not run' not in wl,wl)
ok('card shows its age and needs',('just now' in wl or 'min ago' in wl) and 'Needs:' in wl,wl)
# 6. the / palette
pg.click('#aip textarea');pg.keyboard.type('/side')
W(100)
pal=R("[...document.querySelectorAll('#aip .axcL:not([hidden]) button[data-axc] b')].map(b=>b.textContent)")
ok('/ opens a filtered list',len(pal)>=1 and all('side' in (x+' '+y).lower() for x,y in R("AXC.vis.map(c=>[c.t,c.s])")) and 'Sidechain bass to kick, 3 ways' in pal,pal)
pg.keyboard.press('Backspace');pg.keyboard.press('Backspace');pg.keyboard.press('Backspace');pg.keyboard.press('Backspace');W(60)
n_all=R("AXC.vis.length");ok('/ alone lists every command',n_all==R("AXC.cmds.length"),n_all)
pg.keyboard.type('glue');W(60)
pg.keyboard.press('ArrowDown');pg.keyboard.press('ArrowUp');W(60)
ok('arrows move the highlight',R("AXC.hi")==0 and R("!!document.querySelector('#aip .axcL button.hv')"))
nm=R("AI.msgs.length");pg.keyboard.press('Enter');W(300);idle()
ok('Enter runs the highlighted command',R("AI.msgs.length")==nm+2 and R("AI.msgs[AI.msgs.length-2].t")=='Glue the selected tracks' and R("document.querySelector('#aip textarea').value")=='',R("AI.msgs.slice(-2).map(m=>m.t)"))
pg.keyboard.type('/mix');W(60);pg.keyboard.press('Escape');W(60)
ok('Esc closes the palette, chat stays open',R("document.querySelector('#aip .axcL').hidden&&AI.open&&!AXC.pal"))
pg.keyboard.type('hello');ok('normal typing does not open the palette',R("!AXC.pal&&document.querySelector('#aip .axcL').hidden"));R("document.querySelector('#aip textarea').value='';1")
# 7. A/B compare row
R("selT=S.tracks.find(t=>t.name==='Bass').id;1");pg.click('#aip .axcTabs button[data-axct="Dynamics"]');W(60)
pg.click('#aip .axcL button:has-text("Sidechain bass to kick, 3 ways")');W(300);idle();W(200)
ab=R("[...document.querySelectorAll('#aip .axcAB button')].map(b=>b.textContent)");src=R("[...document.querySelectorAll('#aip .aiq .asgB')].map(b=>b.textContent)")
ok('compare buttons mirrored in a wrapped row',len(src)>=2 and ab==src and R("getComputedStyle(document.querySelector('#aip .axcAB')).flexWrap")=='wrap',(ab,src))
if ab:
    pg.click('#aip .axcAB button[data-axcab="1"]');W(200)
    ok('a compare button switches the variant',R("[...document.querySelectorAll('#aip .aiq .asgB')][1].classList.contains('on')"))
# 8. teach toggle
pg.click('#aip .axcTe');W(200);idle()
ok('teach toggle turns teaching on',R("AIS.teach===true")and R("document.querySelector('#aip .axcTe').classList.contains('on')"))
pg.click('#aip .axcTe');W(200);idle();ok('and off',R("AIS.teach===false"))
# 9. persona and help
ok('persona in the system prompt','experienced producer and mix engineer' in R("AISYS()"))
h=R("aiLocal('xyzzy')");ok('help answer reads as a command list',h.startswith('Commands') and 'check my mix' in h and 'Selected track:' in h,h)
# 10. nothing scrolls sideways
pg.click('#aip .axcTabs button[data-axct="Mix"]');W(80)
SW="[document.getElementById('aip'),...document.querySelectorAll('#aip *')].filter(e=>e.offsetParent!==null&&/auto|scroll/.test(getComputedStyle(e).overflowX)&&e.scrollWidth>e.clientWidth+1).map(e=>e.className+':'+e.scrollWidth+'/'+e.clientWidth)"
sw=R(SW);ok('nothing scrolls sideways (tab open)',not sw,sw)
R("AXC.tab=null;AXC.sig='';AI.msgs=[];aiRender();1");W(100);sw=R(SW);ok('nothing scrolls sideways (welcome)',not sw,sw)
ok('list scrolls vertically when tall',R("(()=>{const l=document.querySelector('#aip .axcL');return parseFloat(getComputedStyle(l).maxHeight)<=300&&getComputedStyle(l).overflowY==='auto'})()"))
ok('console above the picture',R("getComputedStyle(document.querySelector('#aip>.axcB')).zIndex")=='1')
pg.keyboard.press('Escape')
# 11. piano roll context
R("(()=>{const t=S.tracks.find(x=>x.name==='Pad');openPR(t,t.clips[0]);return 1})()");W(400)
R("aiOpen(true);aiRender();1");W(200)
ctx=R("aisCtx()");rr=reach()
ok('piano roll: its chips are all reachable',ctx=='pr' and rr['src']>=6 and not rr['miss'],(ctx,rr))
ok('piano roll chips sit in Write',R("AXC.cmds.filter(c=>c.g==='Write').map(c=>c.t)")[:6]==['Chords from a chord set','Neo-soul chords','Melody over these chords','Bass line','Arp','Try another'],R("AXC.cmds.map(c=>c.t+':'+c.g)"))
ok('no page errors',not al.errors,al.errors[:3])
if len(sys.argv)>2:
    R("(()=>{try{closePR&&closePR()}catch(e){}AI.msgs=[];aiOpen(true);aiRender();AXC.tab='Mix';AXC.sig='';axcSync();return 1})()");W(400)
    bx=R("(()=>{const r=document.getElementById('aip').getBoundingClientRect();return[r.x,r.y,r.width,r.height]})()")
    al.screenshot(sys.argv[2],clip={'x':bx[0],'y':bx[1],'width':bx[2],'height':bx[3]})
al.stop()
print('PASS' if not bad else 'FAIL '+str(len(bad))+': '+', '.join(bad))
sys.exit(1 if bad else 0)
