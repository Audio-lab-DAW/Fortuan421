"""Task MXT: the Mixer shows over the browser drawer / Cards; the last one opened or clicked is on top.
python3 tools/ui-tests/taskMXT.py [index.html]"""
# for: task MXT
import sys,os,json
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','remake'))
from alab import AudioLab
al=AudioLab(sys.argv[1] if len(sys.argv)>1 else 'index.html');al.start()
al.build({'bpm':120,'tracks':[{'name':'Lead','preset':'pluck','clips':[{'start':0,'len':8,'notes':[{'p':60,'s':0,'l':1,'v':.8}]}]}]})
R=al.run;W=al.page.wait_for_timeout;bad=[]
def ok(n,c):
    print(('ok    ' if c else 'FAIL  ')+n)
    if not c:bad.append(n)
# which of the two is on top at the Mixer's centre point
TOP="(()=>{const w=document.getElementById('mixWin'),r=w.getBoundingClientRect();const e=document.elementFromPoint((r.left+r.width/2)*ZOOM,(r.top+r.height/2)*ZOOM);return e&&e.closest('#mixWin')?'mixer':(e&&e.closest('#ib')?'browser':'other')})()"
R("openBrowser(null);1");W(600)
R("openMixer();1");W(600)
ok('Mixer opened after the browser is on top',R(TOP)=='mixer')
R("document.getElementById('ibxBar').dispatchEvent(new PointerEvent('pointerdown',{bubbles:true}));1");W(100)
ok('a press in the browser puts the browser on top',R("document.body.classList.contains('mxtop')")==False)
R("document.getElementById('mixWin').dispatchEvent(new PointerEvent('pointerdown',{bubbles:true}));1");W(100)
ok('a press in the Mixer raises it again',R("document.body.classList.contains('mxtop')")==True)
R("ibxView('cards');1");W(2500)
ok('over Cards too',R(TOP)=='mixer')
R("$('#ib').hidden=true;openBrowser(null);1");W(600)
ok('opening the browser later covers the Mixer',R("document.body.classList.contains('mxtop')")==False)
R("$('#ib').hidden=true;1");W(200)
R("document.getElementById('mixWin').dispatchEvent(new PointerEvent('pointerdown',{bubbles:true}));1");W(100)
ok('closed browser drops the rule',R("document.body.classList.contains('mxtop')")==False)
ok('no page errors',not al.errors)
al.stop();print('task MXT:',len(bad),'failed');sys.exit(1 if bad else 0)
