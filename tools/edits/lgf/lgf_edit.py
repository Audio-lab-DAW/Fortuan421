#!/usr/bin/env python3
"""task LGF (Ilja, 12 Dec 2026): Logic features he picked. Round A: drag mode, finer snap + snap automation, Mod+U loop selection,
skip part, empty space under the tracks. Idempotent: run on a fresh index.html (needs task LGL, PR 373)."""
import sys,os
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
H=os.path.dirname(os.path.abspath(__file__))
s=open(p,encoding='utf-8').read()
def rep(old,new,count=1):
    global s
    n=s.count(old);assert n==count,(n,old[:100]);s=s.replace(old,new)
if '/*LGF-A*/' not in s:
    rep("['sixth','1/16 triplet','1/16T'],['off',","['sixth','1/16 triplet','1/16T'],['tick','Ticks (1/960 beat)','Ticks'],['smp','Samples (finest)','Smp'],['off',")
    rep("q:{beat:1,half:.5,quarter:.25,eighth:.125,t4:2/3,third:1/3,sixth:1/6},","q:{beat:1,half:.5,quarter:.25,eighth:.125,t4:2/3,third:1/3,sixth:1/6,tick:1/960,get smp(){return (S.bpm||120)/60/((typeof ctx!=='undefined'&&ctx&&ctx.sampleRate)||48000)}/* task LGF: one sample at the song tempo */},")
    rep("it('t4'),it('third'),it('sixth'),","it('t4'),it('third'),it('sixth'),{head:'Fine'},it('tick'),it('smp'),")
    rep("{label:'Relative: moved clips keep their offset from the grid',","{label:'Snap automation dots',check:UI.arSnapAut!==false,keep:true,act:()=>{UI.arSnapAut=UI.arSnapAut===false?undefined:false;try{saveUI()}catch(e){}}},{label:'Relative: moved clips keep their offset from the grid',")
    rep("function uvSnapB(b,e){if(uvAk('free',e))return b;","function uvSnapB(b,e){if(uvAk('free',e)||UI.arSnapAut===false)return b;/* task LGF: Snap automation off */")
    rep("const P=loopX();if(P&&S.loopRange&&x>=P.x1-8&&x<=P.x2+8)return;/* task QA 1","{const K=typeof lgfSkipX==='function'&&lgfSkipX();if(K&&x>=K.x1-6&&x<=K.x2+6)return}/* task LGF: the skip band has its own menu */const P=loopX();if(P&&S.loopRange&&x>=P.x1-8&&x<=P.x2+8)return;/* task QA 1")
    anchor="SCM.set('snap.toggle',SCA[SCA.length-1])}catch(e){}"
    i=s.index(anchor);j=s.index('\n',i)
    s=s[:j+1]+open(os.path.join(H,'lgf_a.js'),encoding='utf-8').read()+s[j+1:]
open(p,'w',encoding='utf-8').write(s);print('ok')
