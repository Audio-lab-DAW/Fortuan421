# task WFX stage 21: warp renders heard live while playing; one panel under the bar. Usage: python3 tools/edits/wfx/wfx21_edit.py index.html
import sys,os;p=sys.argv[1];s=open(p,encoding='utf-8').read()
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'wfx21_block.js'),encoding='utf-8').read()
if 'task WFX stage 21 (Ilja' not in s:
  a="/* task WFX stage 7 (Ilja 15 Dec 2026, 20:56-21:11";assert s.count(a)==1;s=s.replace(a,blk+a)
a="if(!c.notes){const B=srcView(c);if(B){const src=ctx.createBufferSource();src.buffer=B.buf;src.connect(I.in);const[o1,d1]=clipAudioSpan(c,bFrom);src.start(t0,o1,d1);reg(ctx,src)}}"
b="if(!c.notes){const B=srcView(c);if(B){const src=ctx.createBufferSource();src.buffer=B.buf;if(c.warp&&c.warp.on&&UI.wfxX!==false){/* task WFX 21: a handle for the live swap */const g=ctx.createGain();src.connect(g);g.connect(I.in);I.wsrc={src,g}}else src.connect(I.in);const[o1,d1]=clipAudioSpan(c,bFrom);src.start(t0,o1,d1);reg(ctx,src)}}"
if b not in s:
  assert s.count(a)==1;s=s.replace(a,b)
open(p,'w',encoding='utf-8').write(s);print('ok')
