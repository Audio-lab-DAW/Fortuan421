# task MSQ 10 (Ilja, 11 Dec 2026, 17:16): Large and Compact in "Mixer size" are really locked: only Dynamic switches by itself. Making a
# Large Mixer narrower snapped it to compact (MSQ's square check called the drag snap without looking at the mode). Now every automatic
# switch is refused in a locked mode; a Large Mixer that is too low grows instead, and its width can shrink freely.
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if 'task MSQ 10' in s: sys.exit('already applied')
def rep(a,b):
    global s
    assert s.count(a)==1,('anchor',a[:80],s.count(a))
    s=s.replace(a,b,1)
rep("function msqSnap(w){if(!OVH27.on","function msqSnap(w){if(UI.mxCmpMan!=null)return;/* task MSQ 10: locked modes never switch */if(!OVH27.on")
rep("try{if(OVH27.on)msqSnap(w);else msqGrow(w,need)}","try{if(OVH27.on&&UI.mxCmpMan==null)msqSnap(w);else if(!OVH27.on)msqGrow(w,need)}")
rep("if(H>vh-16){if(UI.mxCmpMan!==false){ovH27Set(w,true);return}}","if(H>vh-16){if(UI.mxCmpMan==null){ovH27Set(w,true);return}}")
rep("{const _s=ovH27Set;ovH27Set=function(w,cmp){if(UI.mxCmpMan===true&&!cmp)return;","{const _s=ovH27Set;ovH27Set=function(w,cmp){if(UI.mxCmpMan===true&&!cmp)return;if(UI.mxCmpMan===false&&cmp)return;/* task MSQ 10 */")
open(p,'w',encoding='utf-8').write(s);print('ok')
