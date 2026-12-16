# task WLA: python3 tools/edits/wla/wla_edit.py index.html  (idempotent)
import sys,os
p=sys.argv[1];s=open(p,encoding='utf-8').read();blk=open(os.path.join(os.path.dirname(__file__),'wla_block.js'),encoding='utf-8').read()
def rep(a,b,n=1):
  global s
  if b in s: return
  assert s.count(a)==n,(a[:80],s.count(a));s=s.replace(a,b)
# 1. the worker always answers (Smooth fallback when a renderer throws; empty hit list when the hit search throws)
rep('onmessage=async e=>{const d=e.data;if(d.t==="ons"){const o=wrpOnsets(d.x0,d.x1,d.sr);postMessage({t:"ons",buf:d.buf,ons:o,dr:wrpDrum(d.x0,d.x1,d.sr,o)});return}const t0=performance.now();',
    'onmessage=async e=>{const d=e.data;if(d.t==="ons"){let o=[],dr=0;try{o=wrpOnsets(d.x0,d.x1,d.sr);dr=wrpDrum(d.x0,d.x1,d.sr,o)}catch(x){o=[]}postMessage({t:"ons",buf:d.buf,ons:o,dr});return}/* task WLA: always answer */try{const t0=performance.now();')
rep('mode:err?"":d.mode,q:d.q,err},out.map(o=>o.buffer))};\\n\'+wseCx.toString()',
    'mode:err?"":d.mode,q:d.q,err},out.map(o=>o.buffer))}catch(x){let out=null;try{if(d.chs&&d.pts&&!d.part)out=warpRender(d.chs,d.sr,d.pts,d.o).map(o=>o.slice())}catch(y){out=null}postMessage({id:d.id,key:d.key,cid:d.cid,buf:d.buf,ons:null,out,beats:d.beats,sr:d.sr,ms:0,mode:"",q:d.q,err:"render failed: "+String(x&&x.message||x),fail:!out},out?out.map(o=>o.buffer):[])}};\\n\'+wseCx.toString()')
# 2. "warping…" only while a render is really on its way
rep("if(!WARPBUF.has(warpKey(c))){g.fillStyle='#ffd27a';g.font='600 9px Inter,system-ui,sans-serif';g.fillText('warping…',lx,G.y+G.h-4)}",
    "if(typeof wlaShow==='function'?wlaShow(c):!WARPBUF.has(warpKey(c))){g.fillStyle='#ffd27a';g.font='600 9px Inter,system-ui,sans-serif';g.fillText('warping…',lx,G.y+G.h-4)}")
rep("if(!WARPBUF.has(warpKey(c))){g.fillStyle='rgba(255,255,255,.6)';g.font='600 9px Inter,system-ui,sans-serif';g.fillText('warping…',Math.max(G.x,WZ.xa)+6,bot-5)}",
    "if(typeof wlaShow==='function'?wlaShow(c):!WARPBUF.has(warpKey(c))){g.fillStyle='rgba(255,255,255,.6)';g.font='600 9px Inter,system-ui,sans-serif';g.fillText('warping…',Math.max(G.x,WZ.xa)+6,bot-5)}")
# 3. faint marker lines on a warped clip (were .1, hard to see on light waves)
rep("else{const hl=1/lfDev(g);g.fillStyle='rgba(220,224,232,.1)';g.fillRect(Math.round(mx/hl)*hl,G.by,hl,G.y+G.h-G.by)}}/* task WZ, task SWV: hairline */",
    "else{const hl=1/lfDev(g);g.fillStyle=UI.wlaX===false?'rgba(220,224,232,.1)':'rgba(236,240,248,.3)';g.fillRect(Math.round(mx/hl)*hl,G.by,hl,G.y+G.h-G.by)}}/* task WZ, task SWV: hairline; task WLA: a little stronger */")
# 4. the block
if '/* ===== task WLA' not in s:
  a='/* ===== end task WGM ===== */\n';assert s.count(a)==1;s=s.replace(a,a+blk)
open(p,'w',encoding='utf-8').write(s);print('ok')
