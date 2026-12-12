"""Task IBX: the browser drawer (one browser for instruments and effects, live picks, slides up from behind the devices).
python3 tools/ui-tests/taskIBX.py [index.html] [out dir]"""
# for: task IBX
import sys,os,json
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','remake'))
from alab import AudioLab
al=AudioLab(sys.argv[1] if len(sys.argv)>1 else 'index.html');al.start()
al.build({'bpm':120,'tracks':[{'name':'Lead','preset':'pluck','clips':[{'start':0,'len':8,'notes':[{'p':60,'s':0,'l':1,'v':.8}]}]},{'name':'Other','preset':'sub','clips':[]}]})
R=al.run;W=al.page.wait_for_timeout;M=al.page.mouse;K=al.page.keyboard;bad=[]
def ok(name,cond):
    print(('ok    ' if cond else 'FAIL  ')+name)
    if not cond:bad.append(name)
ST=lambda:json.loads(R("JSON.stringify({open:!$('#ib').hidden,sel:ib&&ib.sel,chg:!!(CHG&&ib.chg),add:!!(CHG&&CHG.add),tracks:S.tracks.map(t=>t.name+':'+(t.inst?t.inst.preset:'-')+':'+t.fx.map(f=>f.type).join('+')),selT:S.tracks.findIndex(t=>t.id===selT),undo:UNDO.length,blank:!!fxin.querySelector('.chgph')})"))
def row(k):
    return json.loads(R("(()=>{const c=document.querySelector('#dsbRows .dsbr[data-k=\"%s\"]');c.scrollIntoView({block:'nearest'});const r=c.getBoundingClientRect();return JSON.stringify([r.left+r.width/2,r.top+r.height/2])})()"%k))
R("selT=S.tracks[0].id;UNDO=[];REDO=[];renderFx();1");W(300)
R("openBrowser(null);1");W(500);s=ST()
g=json.loads(R("JSON.stringify([$('#ib').getBoundingClientRect().bottom,$('#fx').getBoundingClientRect().top,getComputedStyle($('#ibTry')).display,!!$('#dsbPv')&&getComputedStyle($('#dsbPv')).display,getComputedStyle($('#lfPiano')).display])"))
ok('opens, nothing added yet',s['open'] and len(s['tracks'])==2)
ok('the drawer ends at the top of the devices panel',abs(g[0]-g[1])<2)
ok('no piano, no preview side, no Piano button',g[2]=='none' and g[3] in(False,'none') and g[4]=='none')
M.click(*row('saw'));W(600);s=ST();ok('first click makes the track, live',s['add'] and s['tracks'][-1]=='Saw lead:saw:' and s['selT']==2 and not s['blank'])
M.click(*row('pad'));W(500);s=ST();ok('next click swaps it on the same track',len(s['tracks'])==3 and s['tracks'][-1]=='Soft pad:pad:')
K.press('Escape');W(500);s=ST();ok('Esc closes and takes the track away',not s['open'] and len(s['tracks'])==2 and s['undo']==0 and s['selT']==0)
R("openBrowser(null);1");W(500);M.click(*row('wtab'));W(400);M.dblclick(*row('plant'));W(600);s=ST();ok('double-click keeps it, one undo step',not s['open'] and s['tracks'][-1]=='Plant:plant:' and s['undo']==1)
R("undo();1");W(400);ok('undo removes it',len(ST()['tracks'])==2)
R("selT=S.tracks[0].id;renderFx();openBrowser(S.tracks[0]);1");W(600);M.click(*row('acid'));W(500);s=ST();ok('change on a track is live',s['chg'] and not s['add'] and s['tracks'][0].startswith('Lead:acid'))
M.click(*json.loads(R("(()=>{const r=document.querySelector('[data-ibxm=fx]').getBoundingClientRect();return JSON.stringify([r.left+9,r.top+9])})()")));W(600);s=ST();ok('Effects switch keeps the pick and shows effects',s['open'] and R("ib.mode")=='fx' and s['tracks'][0].startswith('Lead:acid'))
M.click(*row('reverb'));W(500);M.click(*row('delay'));W(500);s=ST();ok('effect picks are live and swap',s['tracks'][0]=='Lead:acid:delay')
R("$('#ibAdd').click();1");W(500);s=ST();ok('Add keeps the effect',not s['open'] and s['tracks'][0]=='Lead:acid:delay')
R("openBrowser(null);1");W(500);R("ibxView('cards');1");W(2500);r=json.loads(R("JSON.stringify($('#ib').getBoundingClientRect())"));v=al.page.viewport_size
ok('Cards fills nearly the whole window',r['width']>v['width']-40 and r['height']>v['height']-40)
K.press('Escape');W(500);ok('closed, no page errors',not ST()['open'] and not al.errors)
al.stop();print('task IBX:',len(bad),'failed');sys.exit(1 if bad else 0)
