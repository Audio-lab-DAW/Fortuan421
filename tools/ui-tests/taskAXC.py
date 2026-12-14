"""Task AXC: the assistant chat as a console (welcome, five solid command tabs built from the hidden .aiq chips, the / palette, the Teach
toggle, the A/B row, engineer persona) and AXC 2 (command grid, search drawer with tracks and values, context cards, Song popover, simple mode). python3 tools/ui-tests/taskAXC.py [index.html] [shot.png]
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
# header cards are pressed with dispatch_event: a start-up notification can sit over the top of the panel
# 1. empty project: welcome and card without an analysis
R("AMX.res=null;aiOpen(true);AI.msgs=[];aiRender();1");W(300)
wl=R("(()=>{const x=document.querySelector('#aip .aim>.aiw');return x?x.innerText:''})()")
ok('welcome title kept','Hi, I’m axolotl.' in wl,wl)
ok('welcome is technical','gain structure, masking, dynamics, loudness' in wl,wl)
ok('welcome has no song card','THIS SONG' not in wl and R("!document.querySelector('#aip .aim .axcS')"),wl)
ok('chat starts as the plain console (no grid, no list)',R("!AXC.grid&&!document.getElementById('aip').classList.contains('axcGo')&&document.querySelector('#aip .axcL').hidden"))
ok('base context pill hidden, card row shown',R("getComputedStyle(document.querySelector('#aip .aictx')).display==='none'&&!!document.querySelector('#aip>.aih+.axcX [data-axcx=\"song\"]')"))
pg.dispatch_event('#aip .axcX [data-axcx="song"]','click');W(150)
sp=R("(()=>{const p=document.querySelector('#aip>.axcSp');return p&&p.offsetParent?p.innerText:''})()")
ok('Song popover without analysis offers a mix check','SONG' in sp and 'Mix check: not run' in sp and R("!!document.querySelector('#aip .axcSp [data-axcq=\"Check my mix\"]')"),sp)
ok('opening Song starts no analysis',R("AMX.res===null&&!AI.busy"))
ok('Song popover is solid',R("getComputedStyle(document.querySelector('#aip>.axcSp')).backgroundColor")=='rgb(23, 26, 34)')
for _ in range(4):
    pg.keyboard.press('Escape');W(250)
    if not R("!!document.querySelector('#aip>.axcSp')"):break
ok('Esc closes the Song popover',R("!document.querySelector('#aip>.axcSp')&&AI.open"))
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
R("S.loopRange={a:0,b:16};aiRender();1");W(100)
pg.dispatch_event('#aip .axcX [data-axcx="song"]','click');W(150)
sp=R("document.querySelector('#aip>.axcSp').innerText")
ok('Song popover: tempo, tracks, selected, loop (inclusive bars)','124 BPM' in sp and 'Tracks' in sp and 'Bass' in sp and 'bars 1–4' in sp,sp)
pg.dispatch_event('#aip .axcX [data-axcx="song"]','click');W(80);ok('Song card closes its popover',R("!document.querySelector('#aip>.axcSp')"))
# context cards
cards=R("[...document.querySelectorAll('#aip .axcX .axcC')].map(b=>b.innerText)")
ok('cards: Song, selected track, loop bars 1–4 (base pill said 1–5)',cards[0].startswith('Song') and any(c.startswith('Bass') for c in cards) and 'Bars 1–4' in cards and '1–5' in R("document.querySelector('#aip .aictx').textContent"),cards)
R("TSEL.clear();TSEL.add(S.tracks[0].id);TSEL.add(S.tracks[1].id);hdrMark();1");W(60)
cards=R("[...document.querySelectorAll('#aip .axcX .axcC')].map(b=>b.innerText)")
ok('multi-selection shows every selected track (hdrMark hook)',any(c.startswith('Drums') for c in cards) and any(c.startswith('Bass') for c in cards),cards)
R("TSEL.clear();hdrMark();selT=S.tracks[1].id;aiRender();1");W(60)
pg.dispatch_event('#aip .axcX .axcC[data-axcx="t"]:has-text("Bass")','click');W(80)
ok('pressing a track card pins it (accent) and selects it',R("AXC.pin.has(S.tracks[1].id)&&selT===S.tracks[1].id&&document.querySelector('#aip .axcX .axcC.pin[data-axcx=\"t\"]').getAttribute('aria-pressed')==='true'"))
ok('pinned track and loop go to the model as one Scope line','\nScope: tracks Bass; bars 1–4.' in R("AISYS()"),R("AISYS()")[-160:])
pg.dispatch_event('#aip .axcX .axcC[data-axcx="t"]:has-text("Bass")','click');W(80)
ok('pressing again unpins',R("AXC.pin.size===0&&!document.querySelector('#aip .axcX .axcC.pin[data-axcx=\"t\"]')"))
pg.dispatch_event('#aip .axcX [data-axcx="loop"]','click');W(60);ok('loop card toggles its scope',R("!AXC.loopOn&&!/\\nScope: (tracks|bars)/.test(AISYS())"),R("[AXC.loopOn,(AISYS().match(/.{60}Scope:.{60}/)||[''])[0]]"))
pg.dispatch_event('#aip .axcX [data-axcx="loop"]','click');W(60)
R("S.loopRange=null;aiRender();1");W(60)
ok('selection change updates the cards (selectTrack hook)',R("(selectTrack(S.tracks[2].id),[...document.querySelectorAll('#aip .axcX .axcC')].some(b=>b.innerText.startsWith('Pad')))"))
R("selectTrack(S.tracks[1].id);1")
ok('card row at most two rows, no sideways scroll',R("(()=>{const x=document.querySelector('#aip .axcX');return x.offsetHeight<=67&&x.scrollWidth<=x.clientWidth})()"))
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
pg.dispatch_event('#aip .axcX [data-axcx="song"]','click');W(150)
wl=R("document.querySelector('#aip>.axcSp').innerText")
ok('Song popover shows master loudness and peak from the cached check','LUFS' in wl and 'dBFS' in wl and 'Mix check' in wl and 'not run' not in wl,wl)
ok('Song popover shows its age and needs',('just now' in wl or 'min ago' in wl) and 'Needs:' in wl,wl)
pg.keyboard.press('Escape');W(60)
mixc=R("[...document.querySelectorAll('#aip .axcX .axcC em')].map(e=>e.textContent)")
ok('tracks named by the mix check get cards (at most three)','mix' in mixc and mixc.count('mix')<=3,R("[...document.querySelectorAll('#aip .axcX .axcC')].map(b=>b.innerText)"))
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
# AXC 2: command grid
SWA="[document.getElementById('aip'),...document.querySelectorAll('#aip *')].filter(e=>e.offsetParent!==null&&e.scrollWidth>e.clientWidth+1&&/auto|scroll/.test(getComputedStyle(e).overflowX)).map(e=>e.className+':'+e.scrollWidth+'/'+e.clientWidth)"
def clr():
    R("(()=>{const t=document.querySelector('#aip textarea');t.value='';t.dispatchEvent(new Event('input'));return 1})()");W(40)
clr();R("AXC.tab=null;AXC.sig='';axcSync();1")
ok('grid button sits at the end of the tab row, inside 380 px',R("(()=>{const t=document.querySelector('#aip .axcT'),g=t.lastElementChild,p=document.getElementById('aip').getBoundingClientRect();return g.classList.contains('axcGx')&&g.getBoundingClientRect().right<=p.right-8&&p.width<=380&&t.scrollWidth<=t.clientWidth})()"))
pg.click('#aip .axcGx');W(120)
g=R("(()=>{const G=document.querySelector('#aip>.axcG'),cs=getComputedStyle(G);return{vis:!!G.offsetParent,aim:getComputedStyle(document.querySelector('#aip>.aim')).display,tiles:G.querySelectorAll('.axcGr button').length,cmds:AXC.cmds.length,heads:[...G.querySelectorAll('.axcGt')].map(h=>h.textContent),cols:getComputedStyle(G.querySelector('.axcGr')).gridTemplateColumns.split(' ').length,oy:cs.overflowY,bg:cs.backgroundColor,sub:[...G.querySelectorAll('.axcGr button')].every(b=>b.querySelector('b')&&b.querySelector('small')&&b.querySelector('small').textContent.length>5),above:G.getBoundingClientRect().bottom<=document.querySelector('#aip .axcT').getBoundingClientRect().top+1}})()")
ok('grid opens over the message area, above the tabs',g['vis'] and g['aim']=='none' and g['above'],g)
ok('grid shows every command as a tile with title and sub-line',g['tiles']==g['cmds']>=15 and g['sub'],g)
ok('grid has group headings MIX DYNAMICS WRITE ARRANGE SOUND, two columns',g['heads']==['MIX','DYNAMICS','WRITE','ARRANGE','SOUND'] and g['cols']==2,g)
ok('grid is solid and scrolls vertically',g['oy']=='auto' and g['bg']=='rgb(16, 17, 22)',g)
bx=R("(()=>{const r=document.querySelector('#aip>.axcG').getBoundingClientRect();return[r.x+r.width/2,r.y+r.height/2]})()")
pg.mouse.move(bx[0],bx[1]);pg.mouse.wheel(0,400);W(250)
ok('mouse wheel scrolls the grid',R("document.querySelector('#aip>.axcG').scrollTop")>0 or R("(()=>{const G=document.querySelector('#aip>.axcG');return G.scrollHeight<=G.clientHeight})()"))
sw=R(SWA);ok('nothing scrolls sideways (grid)',not sw,sw)
pg.click('#aip .axcGx');W(80);ok('grid button closes it',R("!AXC.grid&&!document.querySelector('#aip>.axcG').offsetParent&&getComputedStyle(document.querySelector('#aip>.aim')).display!=='none'"))
pg.click('#aip .axcGx');W(80);pg.keyboard.press('Escape');W(80);ok('Esc closes the grid',R("!AXC.grid&&AI.open"))
pg.click('#aip .axcGx');W(80);nm=R("AI.msgs.length")
pg.click('#aip .axcG button:has-text("Add a riser into the next section")');W(300);idle()
ok('running a command from the grid closes it',R("!AXC.grid")and R("AI.msgs.length")==nm+2 and R("AI.msgs[AI.msgs.length-2].t")=='Add a riser into the next section')
R("undo();1")
# AXC 2: search drawer
pg.click('#aip textarea');pg.keyboard.type('mas');W(100)
d=R("(()=>{const L=document.querySelector('#aip .axcL');return{vis:!L.hidden,rows:L.querySelectorAll('button[data-axc]').length,hv:L.querySelectorAll('.hv').length,mark:[...L.querySelectorAll('mark')].map(m=>m.textContent),grp:[...L.querySelectorAll('button[data-axc] i')].map(i=>i.textContent),t:[...L.querySelectorAll('button[data-axc] b')].map(b=>b.textContent)}})()")
ok('2 typed characters open the drawer (no slash), at most 6 picks',d['vis'] and 1<=d['rows']<=6 and d['hv']==0,d)
ok('drawer highlights the match and names the group',d['mark'] and all(m.lower()=='mas' for m in d['mark']) and all(x=='Mix' for x in d['grp']),d)
ok('drawer offers mastering targets with values','Master it for pop' in d['t'] or any(t.startswith('Master it for') for t in d['t']),d)
sw=R(SWA);ok('nothing scrolls sideways (drawer)',not sw,sw)
clr();pg.keyboard.type('louder');W(80)
ok('drawer open for "louder"',R("AXC.dr&&AXC.hi===-1"))
nm=R("AI.msgs.length");pg.keyboard.press('Enter');W(400);idle()
ok('Enter with nothing highlighted sends the typed text unchanged',R("AI.msgs[AI.msgs.length-2]&&AI.msgs[AI.msgs.length-2].t")=='louder' and R("AI.msgs.length")==nm+2 and R("!AXC.dr&&document.querySelector('#aip .axcL').hidden"),R("AI.msgs.slice(-2).map(m=>m.t)"))
R("undo();1")
pg.keyboard.type('write tech');W(80)
ok('drawer offers drum genres with values',R("AXC.vis.length>0&&AXC.vis[0].t==='Write techno drums'&&/BPM/.test(AXC.vis[0].s)"),R("AXC.vis.map(c=>c.t+' / '+c.s)"))
pg.keyboard.press('Tab');W(80)
ok('Tab fills the top pick into the box for editing, list closes',R("document.querySelector('#aip textarea').value")=='Write techno drums' and R("!AXC.dr&&document.querySelector('#aip .axcL').hidden"))
pg.keyboard.type(' for 4 bars');W(60)
ok('editing after Tab sends nothing by itself',R("AI.msgs.length")==nm+2 and R("document.querySelector('#aip textarea').value")=='Write techno drums for 4 bars')
clr();pg.keyboard.type('write tech');W(60);pg.keyboard.press('ArrowDown');W(40)
ok('Down highlights the first pick',R("AXC.hi===0&&!!document.querySelector('#aip .axcL button.hv')"))
pg.keyboard.press('Enter');W(400);idle()
ok('Enter on a highlighted pick runs it (APX rule understands it)',R("AI.msgs[AI.msgs.length-2].t")=='Write techno drums' and 'Techno' in R("String(AI.msgs[AI.msgs.length-1].t)") and R("document.querySelector('#aip textarea').value")=='',R("AI.msgs.slice(-2).map(m=>String(m.t).slice(0,120))"))
R("undo();1")
pg.keyboard.type('glue th');W(60);pg.keyboard.press('Escape');W(60)
ok('Esc closes the drawer and keeps the text',R("!AXC.dr&&document.querySelector('#aip .axcL').hidden&&AI.open")and R("document.querySelector('#aip textarea').value")=='glue th')
pg.keyboard.type('e');W(60);ok('typing again reopens it',R("AXC.dr"))
clr();pg.keyboard.type('qqzz');W(60);ok('no list when nothing matches',R("!AXC.dr&&document.querySelector('#aip .axcL').hidden"))
clr();pg.keyboard.type('make the kick louder and wider please');W(60);ok('a normal sentence is not hijacked',R("!AXC.dr&&document.querySelector('#aip .axcL').hidden"))
clr();pg.keyboard.type('@');W(60)
ok('"@" lists the tracks',R("AXC.dr&&AXC.vis.length===S.tracks.length&&AXC.vis.every(c=>c.kind==='trk'&&c.g==='Track')"),R("AXC.vis.map(c=>c.t)"))
pg.keyboard.type('Ba');W(60)
ok('"@Ba" narrows to Bass',R("AXC.vis.map(c=>c.t)")==['@Bass'])
pg.click('#aip .axcL button[data-axc="0"]');W(100)
bid=R("S.tracks.find(t=>t.name==='Bass').id")
ok('picking a track inserts "@Bass" and pins it (selected too)',R("document.querySelector('#aip textarea').value")=='@Bass ' and R("AXC.pin.has(S.tracks.find(t=>t.name==='Bass').id)&&selT===S.tracks.find(t=>t.name==='Bass').id") and R("!!document.querySelector('#aip .axcX .axcC.pin')"))
ok('pinned track goes into the Scope line','Scope: tracks Bass.' in R("AISYS()"))
pg.keyboard.type('make it louder');W(40);nm=R("AI.msgs.length");pg.keyboard.press('Enter');W(400);idle()
ok('the local rules get the text unchanged',R("AI.msgs[AI.msgs.length-2].t")=='@Bass make it louder',R("AI.msgs.slice(-2).map(m=>m.t)"))
R("undo();AXC.pin.clear();aiRender();1")
clr();pg.keyboard.type('add pa');W(60)
ok('a word that starts a track name offers the track',R("AXC.vis.some(c=>c.kind==='trk'&&c.t==='@Pad')"),R("AXC.vis.map(c=>c.t)"))
pg.keyboard.press('ArrowDown');W(30)
while R("AXC.vis[AXC.hi].t")!='@Pad':pg.keyboard.press('ArrowDown');W(20)
pg.keyboard.press('Tab');W(60);ok('Tab on a track pick completes the word to "@Pad"',R("document.querySelector('#aip textarea').value")=='add @Pad ' and R("AXC.pin.has(S.tracks.find(t=>t.name==='Pad').id)"))
R("AXC.pin.clear();aiRender();1")
clr();pg.click('#aip textarea');pg.keyboard.type('make a warm');W(60);nt=R("S.tracks.length")
pg.click('#aip .axcL button:has-text("Make a warm pad")');W(400);idle()
ok('clicking a pick runs it (sound recipe built)',R("AI.msgs[AI.msgs.length-2].t")=='Make a warm pad' and R("S.tracks.length")==nt+1,R("AI.msgs.slice(-1).map(m=>String(m.t).slice(0,100))"))
R("undo();1")
V=R("(()=>{const V=axcVars(),n=g=>V.filter(v=>v.g===g).length;return{mt:V.filter(v=>/^Master it for /.test(v.t)).length,dr:V.filter(v=>/^Write .* drums$/.test(v.t)).length,ar:n('Arrange'),sd:n('Sound'),asg:n('Dynamics'),all:V.length}})()")
ok('values come from the tables: mastering, 19 drum genres, 7 arrangements, 13 recipes, ASG recipes',V['mt']>=12 and V['dr']==19 and V['ar']==7 and V['sd']==13 and V['asg']>=20,V)
ck=R("""(()=>{const bad=[];for(const v of axcVars()){const s=v.t.toLowerCase();
  if(/^master it for /.test(s)){const G=apxMasterGenre(s);if(!/\\bmaster/.test(s)||!G||G[0]==='streaming')bad.push(v.t)}
  else if(/^write .* drums$/.test(s)){if(!APX_DR[apxDrGenre(s)])bad.push(v.t)}
  else if(v.g==='Arrange'){if(!APX_AR[apxArStyle(s)])bad.push(v.t)}
  else if(v.g==='Sound'){if(!apxSdFind(s))bad.push(v.t)}
  else if(v.g==='Dynamics'){if(!/^(sidechain .+ to .+|duck the .+ under .+|glue the drums.*|parallel compression on the drums)$/.test(s)||/\\b(write|make|program|give|add|create|build|new|another|some|a)\\b/.test(s)&&/drums?/.test(s))bad.push(v.t)}}return bad})()""")
ok('every value phrase is understood by its rule classifier',not ck,ck)
for ph,want in [('Sidechain bass to kick, Dynamic EQ','Dynamic EQ'),('Glue the drums with saturation','saturation'),('Arrange my loop, trance style','Trance')]:
    r=R("Promise.resolve(aiLocal(%r)).then(String)"%ph)
    ok('rule answers "%s"'%ph,want.lower() in r.lower() and not r.startswith('Commands'),r[:160]);R("undo();1")
# simple mode
R("UI.axsMode='simple';AXC.sig='';axcSync();1");clr();pg.click('#aip textarea');pg.keyboard.type('write');W(60)
ok('simple mode: drawer offers commands only',R("AXC.dr&&AXC.vis.every(c=>c.src||AXC.cmds.includes(AXC.cmds.find(x=>x.t===c.t)))&&!AXC.vis.some(c=>/drums$/.test(c.t)&&c.t!=='Write drums')"),R("AXC.vis.map(c=>c.t)"))
ok('simple mode: no sub-lines in the list',R("[...document.querySelectorAll('#aip .axcL small')].every(s=>getComputedStyle(s).display==='none')"))
clr();pg.keyboard.type('@');W(60);ok('simple mode: no track picks',R("!AXC.dr"))
clr();pg.click('#aip .axcGx');W(80);ok('simple mode: no sub-lines in tiles',R("[...document.querySelectorAll('#aip .axcG small')].every(s=>getComputedStyle(s).display==='none')"))
pg.click('#aip .axcGx');R("UI.axsMode='advanced';AXC.sig='';axcSync();1");clr()
# popover sideways
R("S.loopRange={a:64,b:128};aiRender();1");pg.dispatch_event('#aip .axcX [data-axcx="song"]','click');W(100)
ok('loop card shows inclusive bars 17–32',R("[...document.querySelectorAll('#aip .axcX .axcC')].some(b=>b.innerText==='Bars 17–32')"))
sw=R(SWA);ok('nothing scrolls sideways (Song popover)',not sw,sw);pg.keyboard.press('Escape');R("S.loopRange=null;aiRender();1")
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
ok('piano roll: a Clip card',R("[...document.querySelectorAll('#aip .axcX .axcC')].some(b=>b.dataset.axcx==='clip')"),R("[...document.querySelectorAll('#aip .axcX .axcC')].map(b=>b.innerText)"))
ok('piano roll chips sit in Write',R("AXC.cmds.filter(c=>c.g==='Write').map(c=>c.t)")[:6]==['Chords from a chord set','Neo-soul chords','Melody over these chords','Bass line','Arp','Try another'],R("AXC.cmds.map(c=>c.t+':'+c.g)"))
# 12. live selection (AXC 3): current card follows selT, master card, closed = no work, checkbox toggles
R("(()=>{closePR&&closePR();AI.msgs=[];aiOpen(true);aiRender();window.__cr=0;const f=axcCtxRow;axcCtxRow=function(){window.__cr++;return f.apply(this,arguments)};return 1})()");W(200)
def cur():return R("[...document.querySelectorAll('#aip .axcX .axcC')].filter(b=>/sel/.test(b.querySelector('em')?b.querySelector('em').textContent:'')).map(b=>b.firstChild?b.textContent:'')")
R("selectTrack(S.tracks[1].id)");W(60);a=cur()
R("selectTrack(S.tracks[2].id)");W(60);b=cur()
ok('selecting track B then C moves the current card',len(a)==1 and len(b)==1 and a!=b,(a,b))
R("window.__r0=AMX.res;selMaster()");W(60);m=cur()
ok('selMaster shows a Master card as current',len(m)==1 and m[0].startswith('Master'),m)
ok('master card shows cached numbers in its tooltip, starts no analysis',R("document.querySelector('#aip .axcX [data-axcx=\"mst\"]').title.length>10&&AMX.res===window.__r0&&!AI.busy"))
R("selMaster()");W(60);bk=cur()
ok('back from master shows a track again',len(bk)==1 and not bk[0].startswith('Master'),bk)
R("selT='__m';renderHeaders()");W(60);ok('renderHeaders path follows a bare selT change',cur()[0].startswith('Master'),cur())
R("selectTrack(S.tracks[0].id);aiOpen(false);window.__cr=0;1");W(60)
R("selectTrack(S.tracks[1].id);selMaster();selMaster();selectTrack(S.tracks[2].id);hdrMark();renderHeaders();1");W(60)
ok('chat closed: the card row is never rendered',R("window.__cr")==0,R("window.__cr"))
R("aiOpen(true);1");W(100)
ok('reopened: card row current again',len(cur())==1,cur())
R("(()=>{const w=document.querySelector('#aip .aim');const l=document.createElement('label');l.className='asset';l.innerHTML='<input type=checkbox id=axcCk>';w.appendChild(l);return 1})()")
pg.click('#axcCk');W(60)
ok('a checkbox inside #aip toggles on click',R("document.getElementById('axcCk').checked===true"))
ok('panel carries no data-axc attribute',R("!document.getElementById('aip').hasAttribute('data-axc')"))
ok('no page errors',not al.errors,al.errors[:3])
if len(sys.argv)>2:
    R("(()=>{try{closePR&&closePR()}catch(e){}AI.msgs=[];aiOpen(true);aiRender();AXC.tab='Mix';AXC.sig='';axcSync();if(selT!=='__m')selMaster();return 1})()");W(400)
    bx=R("(()=>{const r=document.getElementById('aip').getBoundingClientRect();return[r.x,r.y,r.width,r.height]})()")
    al.screenshot(sys.argv[2],clip={'x':bx[0],'y':bx[1],'width':bx[2],'height':bx[3]})
al.stop()
print('PASS' if not bad else 'FAIL '+str(len(bad))+': '+', '.join(bad))
sys.exit(1 if bad else 0)
