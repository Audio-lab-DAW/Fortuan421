#!/usr/bin/env python3
"""task PSH (Ilja, 11 Dec 18:20): Push Shift must count only while it is physically held. Re-runnable:
python3 tools/edits/psh_shift_release.py index.html"""
import sys
p=sys.argv[1];s=open(p).read()
if 'task PSH (Ilja' in s: print('already there');sys.exit()
A='/* ===== end of task PMX ===== */'
assert s.count(A)==1
B='''/* task PSH (Ilja, 11 Dec 18:20): Shift sometimes stayed held after letting go: a release that an inner Push wrapper (a browser list,
   MIDI learn, a mapping) handled itself never reached the line that clears it. This wrapper is put on last (after every block has run), so
   it sees every Shift message first: Shift = exactly what the button says, press or release; a Push (re)connecting starts with it up. */
setTimeout(()=>{try{const pf=CTL.profs.find(p=>p.id==='push1');if(!pf)return;const _m=pf.msg,_a=pf.attach;
  pf.msg=function(d,a){try{if(a&&(a[0]&0xf0)===0xB0&&a[1]===49&&d&&d.p1)p1b(d).shift=a[2]>0}catch(e){}return _m.apply(this,arguments)};
  if(typeof _a==='function')pf.attach=function(d){const r=_a.apply(this,arguments);try{if(d&&d.p1)p1b(d).shift=false}catch(e){}return r}}catch(e){console.error('Fortuan 4:2:1 Push Shift',e)}},0);
'''
s=s.replace(A,B+A);open(p,'w').write(s);print('ok')
