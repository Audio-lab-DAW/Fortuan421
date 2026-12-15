"""Task KIN: key inputs (notes played into the resonators).
python3 tools/ui-tests/taskKIN.py [index.html]   (AL_CHROME=/usr/bin/google-chrome locally)
Proves: the Comb and Resonator has Pitch from (Fixed / Played notes) and a Notes from list of the instrument tracks; with Played notes a live key sets
the pitch the web worklet gets (A4 = 440 Hz), Fixed ignores keys; Resonant Matter and Filament list 'MIDI track' and a Notes from list.
The native half (421Thalamus: bus_graph.h, dev_cmb.h) compiles clean (g++ -fsyntax-only); no native sound test yet."""
# for: task KIN
import sys,os
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','remake'))
if os.environ.get('AL_CHROME'):
    from playwright.sync_api._generated import BrowserType
    _l=BrowserType.launch
    BrowserType.launch=lambda self,**k:_l(self,executable_path=os.environ['AL_CHROME'],**k)
from alab import AudioLab
al=AudioLab(sys.argv[1] if len(sys.argv)>1 else 'index.html');al.start()
al.build({'bpm':120,'tracks':[{'name':'Keys','preset':'keys','clips':[{'start':0,'len':4,'notes':[]}]},{'name':'Pad','preset':'keys','clips':[{'start':0,'len':4,'notes':[]}],'fx':[{'type':'afilt'}]}]})
R=al.run;bad=[]
def ok(name,cond,info=''):
    print(('ok    ' if cond else 'FAIL  ')+name+(('  '+str(info)) if info else ''))
    if not cond:bad.append(name)
ok('comb has Pitch from and Notes from',R("(()=>{try{ndDefAll&&0}catch(e){}if(!FXDEF.comb&&typeof sndDefCmb==='function')sndDefCmb();const s=FXSEL.comb||[];return s.some(x=>x[0]==='psrc')&&s.some(x=>x[0]==='ptrk')})()"))
ok('physical devices list MIDI track',R("PHYMR.sel.some(x=>x[0]==='ksrc'&&x[2].includes('MIDI track'))&&PHYFR.sel.some(x=>x[0]==='ksrcT')"))
r=R("""(()=>{const kt=S.tracks[0],o={};kinFill();o.list=KINO.map(x=>x[0]).join();
 const X={cur:{},set(p){this.cur=p;this.f=sndCmbMap(p).freq}};KIN.X.add(X);
 X.set({psrc:'notes',ptrk:String(kt.id),freq:220,chord:'single',mode:'res'});o.before=X.f;
 KIN.last[kt.id]=69;X.set(X.cur);o.a4=X.f;KIN.last[kt.id]=57;X.set(X.cur);o.a3=X.f;
 X.set({psrc:'fixed',ptrk:String(kt.id),freq:220,chord:'single',mode:'res'});o.fixed=X.f;KIN.X.delete(X);return o})()""")
print(r)
ok('list has the instrument tracks',len(r['list'].split(','))>=3)
ok('no key yet = Pitch knob',abs(r['before']-220)<1e-6)
ok('A4 = 440 Hz',abs(r['a4']-440)<1e-6)
ok('A3 = 220 Hz',abs(r['a3']-220)<1e-6)
ok('Fixed ignores keys',abs(r['fixed']-220)<1e-6)
al.stop()
print('FAILED: '+', '.join(bad) if bad else 'all ok');sys.exit(1 if bad else 0)
