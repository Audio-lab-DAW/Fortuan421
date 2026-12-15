"""Task AXM: the assistant console tabs list everything the built-in rules can do, in sections, and every extra row is answered by a rule.
python3 tools/ui-tests/taskAXM.py [index.html]   (AL_CHROME=/usr/bin/google-chrome locally)"""
# for: task AXM
import sys,os,json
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
K=[{'p':36,'s':b,'l':.25,'v':.95} for b in range(16)]
B=[{'p':33+(b//4%2)*5,'s':b+.5,'l':.4,'v':.9} for b in range(16)]
P=[{'p':p,'s':s,'l':3.9,'v':.7} for s in (0,4,8,12) for p in (57,60,64,69)]
L=[{'p':72+(i%5),'s':i*.5,'l':.45,'v':.85} for i in range(32)]
SONG={'bpm':124,'tracks':[{'name':'Drums','preset':'drums','clips':[{'start':0,'len':16,'notes':K}]},
 {'name':'Bass','preset':'sub','clips':[{'start':0,'len':16,'notes':B}]},
 {'name':'Pad','preset':'pad','clips':[{'start':0,'len':16,'notes':P}]},
 {'name':'Lead','preset':'saw','clips':[{'start':0,'len':16,'notes':L}]}]}
al.build(SONG)
R("selT=S.tracks[2].id;aiOpen(true);AI.msgs=[];aiRender();1");W(300)
per={}
for t in ['Mix','Dynamics','Write','Arrange','Sound']:
    pg.click('#aip .axcTabs button[data-axct="%s"]'%t);W(100)
    per[t]=R("[...document.querySelectorAll('#aip .axcL:not([hidden]) > *')].map(b=>b.classList.contains('axmH')?'## '+b.textContent:b.querySelector&&b.querySelector('b')?b.querySelector('b').textContent:'--')")
    rows=[x for x in per[t] if not x.startswith('##') and x!='--']
    ok('tab %s: chips first, then sections, 15+ commands'%t,len(rows)>=15 and not per[t][0].startswith('##') and any(x.startswith('##') for x in per[t]),(len(rows),per[t][:3]))
ok('Mix lists genre masters and the extra fixes','## Master for a genre' in per['Mix'] and 'Master it for techno' in per['Mix'] and 'Make the lows mono' in per['Mix'])
ok('Dynamics lists every sidechain way','Sidechain bass to kick, spectral ducking' in per['Dynamics'] and 'Put a drum bus on the drums' in per['Dynamics'])
ok('Write lists drums by genre','Write amapiano drums' in per['Write'] and 'Rich chords in A minor for 8 bars' in per['Write'])
ok('transitions and B versions moved to Arrange','Transition into bar 17' in per['Arrange'] and 'Make a B version of this loop' in per['Arrange'] and 'Transition into bar 17' not in per['Sound'])
ok('Sound lists the recipes and spaces','Make a reese bass' in per['Sound'] and 'Set up shared spaces' in per['Sound'])
ok('every row has a sub-line',R("[...document.querySelectorAll('#aip .axcL button[data-axc]')].every(b=>b.querySelector('small')&&b.querySelector('small').textContent.length>8)"))
pg.click('#aip .axcTabs button[data-axct="Sound"]');W(80)
pg.click('#aip .axcTabs button[data-axct="Dynamics"]');W(80)
pg.click('#aip .axcL button[data-axc]:has-text("Ways to glue")');
for _ in range(100):
    if not R("AI.busy"):break
    W(100)
ok('clicking an extra row runs it',R("AI.msgs.some(m=>/Ways to glue here/.test(String(m.t||'')))"),R("AI.msgs.slice(-1).map(m=>String(m.t||'').slice(0,80))"))
ok('palette has them too',R("AXC.cmds.length")>=120,R("AXC.cmds.length"))
pg.click('#aip .axcGx');W(150)
ok('grid shows section titles',R("document.querySelectorAll('#aip .axcG .axmH').length")>=5)
pg.click('#aip .axcGx');W(80)
fails=[]
for c in ['Make the lows mono','Add harmonics to the bass','Ways to sidechain','Neo-soul chords for 8 bars','Chords 1 6 4 5 for 8 bars','Write a sparse melody over the chords','Lock the bass to the kick, between the kicks','Make a B version with inverted chords','Silence gap before bar 3','Make this sound darker','Set up two shared spaces']:
    al.build(SONG);R("selT=S.tracks[2].id;1")
    r=str(R("(async()=>{try{let x=aiLocal(%s);if(x&&x.then)x=await x;return String(x)}catch(e){return 'ERR '+e.message}})()"%json.dumps(c)))
    if r.startswith('ERR') or r.startswith('I can do risers') or 'could not' in r:fails.append((c,r[:120]))
ok('extra phrases are answered by a rule',not fails,fails)
R("UI.axmX=false;1")
print('\n%d failed'%len(bad) if bad else '\nall passed');al.stop() if hasattr(al,'stop') else None
sys.exit(1 if bad else 0)
