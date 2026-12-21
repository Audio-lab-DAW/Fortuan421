#!/usr/bin/env python3
"""task CPH (Ilja, 21 Dec 2026): the Capture window keeps what you played and heard instead of scrolling it away.
- MIDI lane runs on the track's play clock (cpxClk: moves only while you play), keeps the last 1,000 notes, wheel scrolls back.
- Sound buffer stops writing after 1.5 s of silence, so its lane holds still until sound comes back.
- Drag a chosen part of the MIDI lane straight onto the arrangement.
- Fix: Mix/Input after the audio context was rebuilt ('different audio context')."""
import sys,io
P=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=io.open(P,encoding='utf-8').read()
def rep(a,b,n=1):
    global s
    c=s.count(a)
    if c!=n: sys.exit(f'anchor count {c}!={n}: {a[:80]}')
    s=s.replace(a,b)
if 'task CPH' in s: sys.exit('already applied')
# 1) worklet: silence gate (no writes after 1.5 s below -74 dBFS), peaks carry the write counter and whether it is moving
rep("this.wA=0;this.wB=0;this.wC=0;","this.wA=0;this.wB=0;this.wC=0;this.sil=0;this.hold=Math.round(1.5*sr);")
rep("this.port.postMessage({t:'peaks',p:out,f:Math.min(1,this.g/this.n)},[out.buffer])}",
    "this.port.postMessage({t:'peaks',p:out,f:Math.min(1,this.g/this.n),g:this.g,a:this.sil<=this.hold?1:0},[out.buffer])}")
rep("process(ins){const i=ins[0];if(i&&i.length&&i[0]){const l=i[0],r=i[1]||i[0],nA=this.nA;let m=0;for(",
    "process(ins){const i=ins[0];if(i&&i.length&&i[0]){const l=i[0],r=i[1]||i[0],nA=this.nA;let m=0;{let q=0;for(let k=0;k<l.length;k++){const a=l[k],b=r[k],x=a<0?-a:a,y=b<0?-b:b;if(x>q)q=x;if(y>q)q=y}if(q<2e-4){this.sil+=l.length;if(this.sil>this.hold)return true}else this.sil=0}for(")
rep("if(d.t==='peaks'){RBUF.peaks=d.p;RBUF.fill=d.f;capDrawWave()}","if(d.t==='peaks'){RBUF.peaks=d.p;RBUF.fill=d.f;if(d.g!=null){RBUF.g=d.g;RBUF.act=d.a}capDrawWave()}")
# 2) fix: a sound buffer made on an older audio context cannot be connected to the new one
rep("async function capListen(src){ensureCtx();if(RBUF.starting)return;RBUF.starting=true;try{if(!RBUF.node){",
    "async function capListen(src){ensureCtx();if(RBUF.starting)return;RBUF.starting=true;try{const ob=outBus||master;if(RBUF.node&&(RBUF.node.context!==ctx||(ob&&ob.context!==RBUF.node.context))){capUnhook();try{RBUF.node.port.onmessage=null}catch(e){}RBUF.node=null;RBUF.peaks=null;RBUF.fill=0;RBUF.g=0}if(!RBUF.node){")
rep("Both lanes scroll past, the newest moment on the right.<br><br><b>Drag across a lane</b> to choose a part, then press its <b>Keep</b> button.",
    "Both lanes move only while you play or sound is coming in, so nothing slides away while you pause. MIDI remembers your last 1,000 notes per track: scroll the lane to look further back.<br><br><b>Drag across a lane</b> to choose a part, then press its <b>Keep</b> button, or drag the chosen notes straight onto the arrangement.")
# 3) the new block, right before the task CPX 4 comment
blk=io.open(__file__.replace('.py','_block.js'),encoding='utf-8').read()
rep("const C3CSS=`","\n"+blk+"\nconst C3CSS=`")
io.open(P,'w',encoding='utf-8').write(s)
print('ok')
