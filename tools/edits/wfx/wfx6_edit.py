# task WFX stage 6 (Ilja 15 Dec 2026, 20:41: "it's still zooming", "sometimes it doesn't move the audio ... not as snappy and dynamic as in Ableton"):
#   the track no longer grows taller in the warp view (only up to 72 px when it is smaller), a marker edit re-renders only the part
#   around the moved markers and splices it into the last render with short crossfades, the hits of other clips are asked for one at a time.
#   python3 tools/edits/wfx/wfx6_edit.py index.html  (after wfx5_edit.py)
import sys,os
p=sys.argv[1] if len(sys.argv)>1 else 'index.html';s=open(p,encoding='utf-8').read()
assert 'task WFX stage 5' in s
if 'task WFX stage 6' in s:print('already applied');sys.exit(0)
def rep(a,b):
  global s
  n=s.count(a);assert n==1,(n,a[:120]);s=s.replace(a,b,1)
rep("lgzTh=function(x){const b=_lz.apply(this,arguments);if(!WZ.on||!WZ.t||UI.wzTall===false)return b;const t=typeof x==='number'?S.tracks[x]:x;if(t!==WZ.t)return b;",
    "lgzTh=function(x){const b=_lz.apply(this,arguments);if(!WZ.on||!WZ.t||UI.wzTall===false)return b;const t=typeof x==='number'?S.tracks[x]:x;if(t!==WZ.t)return b;if(UI.wzTall!==true&&UI.wfxX!==false)return Math.max(b,72)/* task WFX stage 6: no zoom */;")
rep("lgzTh=function(x){const b=_lz.apply(this,arguments);if(!WG.tr||!WZ.on||UI.wzTall===false)return b;",
    "lgzTh=function(x){const b=_lz.apply(this,arguments);if(!WG.tr||!WZ.on||UI.wzTall===false||(UI.wzTall!==true&&UI.wfxX!==false))return b;")
old="""  const chs=[];for(let i=0;i<B.buf.numberOfChannels;i++)chs.push(B.buf.getChannelData(i).slice());
  const og=c.start-c.off,pts=c.warp.pts.map(q=>({s:q.s,t:tmapOn()?secSpan(og,og+q.b):q.b*60/S.bpm})),id=++WARPQ.seq;WARPQ.jobs.set(k,id);if(typeof WFX==='object')WFX.run.set(c.id,{id,t:performance.now()});
  warpWorker().postMessage({o:typeof wfxOpt==='function'?wfxOpt(c):null,id,key:k,cid:c.id,buf:c.buf,mode:c.warp.mode==='cx'&&!wseOn()?'':c.warp.mode||'',q:c.warp.q||'',chs,sr:B.buf.sampleRate,pts,beats:c.warp.pts[c.warp.pts.length-1].b},chs.map(a=>a.buffer))}"""
new="""  const og=c.start-c.off,pts=c.warp.pts.map(q=>({s:q.s,t:tmapOn()?secSpan(og,og+q.b):q.b*60/S.bpm})),id=++WARPQ.seq;WARPQ.jobs.set(k,id);if(typeof WFX==='object')WFX.run.set(c.id,{id,t:performance.now()});
  let o=typeof wfxOpt==='function'?wfxOpt(c):null,chs=null,sp=pts;const pr=typeof WFX==='object'&&UI.wfxX!==false?wfxPart(c,pts,o,B,id):null;/* task WFX stage 6: only the part that changed */
  if(pr){chs=pr.chs;sp=pr.pts;o=pr.o}else{chs=[];for(let i=0;i<B.buf.numberOfChannels;i++)chs.push(B.buf.getChannelData(i).slice())}
  warpWorker().postMessage({o,id,key:k,cid:c.id,buf:c.buf,mode:c.warp.mode==='cx'&&!wseOn()?'':c.warp.mode||'',q:c.warp.q||'',chs,sr:B.buf.sampleRate,pts:sp,part:!!pr,beats:c.warp.pts[c.warp.pts.length-1].b},chs.map(a=>a.buffer))}"""
rep(old,new)
rep("""if(d.ons&&d.buf)WRPON.set(d.buf,d.ons);if(WARPQ.jobs.get(d.key)===d.id)WARPQ.jobs.delete(d.key);if(typeof WFX==='object')wfxDone(d);ensureCtx();
  const ab=ctx.createBuffer(d.out.length,d.out[0].length,d.sr);d.out.forEach((a,i)=>ab.copyToChannel(a,i));
  const W={buf:ab,peaks:peaks(ab),full:d.beats};""",
"""const pm=typeof WFX==='object'?WFX.pm.get(d.id):null;if(pm)WFX.pm.delete(d.id);if(d.ons&&d.buf&&!(pm&&pm.W))WRPON.set(d.buf,d.ons);if(WARPQ.jobs.get(d.key)===d.id)WARPQ.jobs.delete(d.key);if(typeof WFX==='object')wfxDone(d);ensureCtx();
  let ab;if(pm&&pm.W)ab=wfxSplice(pm,d.out,d.sr);else{ab=ctx.createBuffer(d.out.length,d.out[0].length,d.sr);d.out.forEach((a,i)=>ab.copyToChannel(a,i))}
  const W={buf:ab,peaks:peaks(ab),full:d.beats};if(pm)W.wfx={base:pm.base,pts:pm.pts};""")
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'wfx6_block.js'),encoding='utf-8').read()
a="/* a marker just made by a press-drag on the wave that was let go";rep(a,blk+a)
rep("var WFX={ms:.010,px:4,gs:.002,made:0,run:new Map(),wait:new Set(),nb:new Set()};","var WFX={ms:.010,px:4,gs:.002,made:0,run:new Map(),wait:new Set(),nb:new Set(),pm:new Map(),nbw:0};")
# the hits of the clips around: one job at a time, never ahead of a render
rep("function wfxFlush(){if(!WFX.nb.size||WFX.run.size)return;const L=[...WFX.nb];WFX.nb.clear();for(const q of L)try{wrpOns(q)}catch(e){}}",
    "function wfxFlush(){if(!WFX.nb.size||WFX.run.size)return;for(const q of WFX.nb){WFX.nb.delete(q);if(WRPON.get(q.buf)==='p'||Array.isArray(WRPON.get(q.buf))&&WRPDR.has(q.buf))continue;try{wrpOns(q)}catch(e){}return}}")
rep("function warpDone(e){const d=e.data;if(d.t==='ons'){WRPON.set(d.buf,d.ons);if(d.dr!=null)WRPDR.set(d.buf,d.dr);dirty=true;warpSync(true);return}",
    "function warpDone(e){const d=e.data;if(d.t==='ons'){WRPON.set(d.buf,d.ons);if(d.dr!=null)WRPDR.set(d.buf,d.dr);dirty=true;warpSync(true);if(typeof WFX==='object')wfxFlush();return}")
open(p,'w',encoding='utf-8').write(s);print('ok')
# the Markers on hits wrapper must sit after stage 3's (outermost), so move it there
s=open(p,encoding='utf-8').read()
i=s.index('/* Ilja 15 Dec 20:46');j=s.index('\n',s.index("return _a.apply(this,arguments)}}",i))+1;b2=s[i:j];s=s[:i]+s[j:]
k=s.index("toast(n?n+' markers added on the hits Find hits shows");k=s.index('\n',k)+1;s=s[:k]+b2+s[k:];open(p,'w',encoding='utf-8').write(s);print('moved')
