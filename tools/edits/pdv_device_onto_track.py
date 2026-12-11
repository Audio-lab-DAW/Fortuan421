#!/usr/bin/env python3
"""task PDV (Ilja, 11 Dec 17:59): on the Push, Device + Select on an instrument puts it on the selected instrument track (as the app's
change-instrument does) instead of making a new track. Add Track (53) still makes new tracks; effects already go on the selected track.
Re-runnable: python3 tools/edits/pdv_device_onto_track.py index.html"""
import sys
p=sys.argv[1];s=open(p).read()
if 'task PDV (Ilja' in s: print('already there');sys.exit()
A='/* ===== end of task PMX ===== */'
assert s.count(A)==1
B='''/* task PDV (Ilja, 11 Dec 17:59): Device + Select on an instrument goes onto the track you are on (the selected instrument track; its
   instrument is swapped, one undo step), not onto a new track. Add Track keeps making new tracks; audio tracks still get a new one. */
const PDV={t:null};
{const _p=pbrPick;pbrPick=function(d){const B=d&&d.p1&&d.p1.br,t=curT();PDV.t=B&&B.kind==='dev'&&t&&S.tracks.includes(t)&&t.kind==='inst'&&t.inst?t:null;try{return _p.apply(this,arguments)}finally{PDV.t=null}}}
{const _c=chooseIB;chooseIB=function(){try{if(PDV.t&&PBR.pick&&ib&&ib.mode!=='fx'&&!ib.track)ib.track=PDV.t}catch(e){}return _c.apply(this,arguments)}}
'''
s=s.replace(A,B+A);open(p,'w').write(s);print('ok')
