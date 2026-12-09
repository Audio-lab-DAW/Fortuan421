# task P1E (vNEXT): Push 1 single-colour buttons that are "on" or set to Bright send 127 instead of 4 (Ilja's LED test on his Push, 9 Dec 2026:
# 127 is much brighter than 4; Ableton's scripts send 4). Dim stays 1, off stays 0. Also the Settings text.
import sys,re
p=sys.argv[1];s=open(p,encoding='utf-8').read()
def rep(a,b):
    global s
    assert s.count(a)==1,a[:60]
    s=s.replace(a,b)
rep("function p1gLed(d,n,v){const one=L=>[0,1,4][L];","function p1gLed(d,n,v){const one=L=>[0,1,127][L];/* 127 lights the one-colour buttons much brighter than 4 (tested on a real Push 1, 9 Dec 2026) */")
rep("Push 1 buttons have two steps, dim and bright; the slider snaps to them.","Push 1 buttons have two steps, dim and bright (sent as 127, much brighter than Ableton’s 4); the slider snaps to them.")
v=re.search(r"const VERSION='0\.(\d+)'",s);nv='0.%03d'%(int(v.group(1))+1);s=s.replace(v.group(0),"const VERSION='"+nv+"'",1);print('version',nv)
open(p,'w',encoding='utf-8').write(s);print('ok')
