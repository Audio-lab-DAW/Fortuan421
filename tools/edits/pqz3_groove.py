# task PQZ 3 (Ilja, 13 Dec 2026): the groove pack for the piano roll's Quantize. The target can be the grid, a groove from the pool,
# or the hits of another track (its notes, or the hits found in its audio). On the grid, "Straight or triplet by itself" picks per beat.
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if 'task PQZ 3' in s: sys.exit('already applied')
def rep(a,b,n=1):
    global s
    assert s.count(a)==n,('anchor',a[:80],s.count(a))
    s=s.replace(a,b)
rep("rg:0,ob:0,ch:true,pk:false},UI.pqz||{})};","rg:0,ob:0,ch:true,pk:false,src:'grid',gv:1,tk:'',au:false},UI.pqz||{})};")
rep("function pqzPocket(G,g){const O=PQZ.o;if(!G.length)return 0;let a=0;for(const x of G)a+=x.b-pqzNear(x.b,g,O.sw);return a/G.length}",
r"""/* task PQZ 3: where a start should go. pqzFn(bases) returns x => target for the chosen source: the grid (with swing; per beat straight or
   triplet when "by itself" is on), a groove of the pool (its 1/16 steps with their shifts), or another track's hits (notes, or hits found
   in audio; a start with no hit within half a grid step falls back to the grid). Built once per quantize, never per frame. */
const PQZH=new WeakMap();
function pqzTracks(){return S.tracks.filter(t=>t.id!==PR.tid&&t.clips&&t.clips.some(c=>c.notes?c.notes.length:c.buf))}
function pqzHits(t,base){const out=[],bps=S.bpm/60;for(const c of t.clips){const og=c.start-(c.off||0),lo=c.off||0,hi=lo+c.len;
    if(c.notes){for(const n of c.notes)if(!n.m&&n.s>=lo-1e-6&&n.s<hi)out.push(og+n.s-base)}
    else if(c.buf){const B=BUFS.get(c.buf);if(!B)continue;let on=PQZH.get(B);if(!on){on=audioOnsets(B.buf);PQZH.set(B,on)}const W=c.warp&&c.warp.on&&c.warp.pts;for(const sec of on){const b=W?warpMap(W,sec):sec*bps;if(b>=lo-1e-6&&b<hi)out.push(og+b-base)}}}
  return out.sort((a,b)=>a-b)}
function pqzFn(bs){const O=PQZ.o,g=pqzGrid(),o=prClip(),base=o?o.c.start-(o.c.off||0):0,grid=x=>pqzNear(x,g,O.sw);
  if(O.src==='groove'){const L=feelGrooves(),G=(L[O.gv]||L[0])[2];return x=>{const ab=base+x,st=Math.round(ab/.25),i=((st%16)+16)%16;return st*.25+G.t[i]*.25-base}}
  if(O.src==='track'){const t=S.tracks.find(t=>t.id===O.tk)||pqzTracks()[0],H=t?pqzHits(t,base):[];if(!H.length)return grid;
    return x=>{let lo=0,hi=H.length-1;while(lo<hi){const m=(lo+hi)>>1;if(H[m]<x)lo=m+1;else hi=m}const a=H[lo],b=lo?H[lo-1]:a,h=Math.abs(a-x)<Math.abs(b-x)?a:b;return Math.abs(h-x)<=g/2?h:grid(x)}}
  if(O.au&&(!O.g||O.mod==='s')&&O.sw<=50){const gt=g*2/3,E=new Map();for(const b of bs){const k=Math.floor(b+g/2),e=E.get(k)||[0,0,0];e[0]+=Math.abs(Math.round(b/g)*g-b);e[1]+=Math.abs(Math.round(b/gt)*gt-b);e[2]++;E.set(k,e)}
    return x=>{const e=E.get(Math.floor(x+g/2)),q=e&&e[2]>1&&e[1]<e[0]-1e-6?gt:g;return Math.round(x/q)*q}}
  return grid}
function pqzSrcName(){const O=PQZ.o;if(O.src==='groove'){const L=feelGrooves();return'the '+(L[O.gv]||L[0])[0]+' groove'}if(O.src==='track'){const t=S.tracks.find(t=>t.id===O.tk)||pqzTracks()[0];return t?'the hits of '+t.name:pqzName()}return pqzName()+(O.au&&(!O.g||O.mod==='s')&&O.sw<=50?' (straight or triplet)':'')}
function pqzPocket(G,near){if(!G.length)return 0;let a=0;for(const x of G)a+=x.b-near(x.b);return a/G.length}""")
rep("if(O.st){const G=pqzGroups(ns),pk=O.pk?pqzPocket(G,g):0;for(const x of G){const t=pqzNear(x.b-pk,g,O.sw),",
    "if(O.st){const G=pqzGroups(ns),near=pqzFn(G.map(x=>x.b)),pk=O.pk?pqzPocket(G,near):0;for(const x of G){const t=near(x.b-pk),")
rep("let off=0,far=0,a=0,q=0,pl=0;const D=[];\n  for(const n of T.ns){const o=pv&&pv.m.get(n),b=o?o.s+(o.qo||0):pqzBase(n),d=b-pqzNear(b,g,O.sw);",
    "let off=0,far=0,a=0,q=0,pl=0;const D=[],bo=n=>{const o=pv&&pv.m.get(n);return o?o.s+(o.qo||0):pqzBase(n)},near=pqzFn(T.ns.map(bo));\n  for(const n of T.ns){const o=pv&&pv.m.get(n),b=bo(n),d=b-near(b);")
# toast + menu use the source's name
rep("' to '+nm+(O.str<100?","' to '+(grid?nm:pqzSrcName())+(O.str<100?")
rep("{label:'Quantize',sub:pqzName()+' · '","{label:'Quantize',sub:pqzSrcName()+' · '")
rep("(st.off?st.off+' off the '+esc(pqzName())+' grid, furthest '+st.ms+' ms':'all on the '+esc(pqzName())+' grid')",
    "(st.off?st.off+' off '+(O.src==='grid'?'the '+esc(pqzName())+' grid':esc(pqzSrcName()))+', furthest '+st.ms+' ms':'all on '+(O.src==='grid'?'the '+esc(pqzName())+' grid':esc(pqzSrcName())))")
# quick grid chips in the menu always mean the plain grid
rep("if(grid){O.g=grid[0];O.mod=grid[1]}pushUndo();pqzDo(T.ns);const nm=pqzName();if(grid){O.g=was[0];O.mod=was[1]}",
    "const ws=O.src;if(grid){O.g=grid[0];O.mod=grid[1];O.src='grid'}pushUndo();pqzDo(T.ns);const nm=pqzName();if(grid){O.g=was[0];O.mod=was[1];O.src=ws}")
# the panel: a "Quantize to" row above the grid
rep("""  return`<div class="seg fsg pqg">${[[0,'Snap'],""",
r"""  const TR=pqzTracks(),GL=feelGrooves(),au=O.src==='grid'&&(!O.g||O.mod==='s');if(O.src==='track'&&!TR.some(t=>t.id===O.tk))O.tk=TR[0]?TR[0].id:'';
  const srow=`<div class="pqsrc"><span>Quantize to</span><div class="seg fsg">${[['grid','Grid'],['groove','Groove'],['track','Track']].map(([k,l])=>`<button data-pqs="${k}" class="${O.src===k?'on':''}"${k==='track'&&!TR.length?' disabled':''} title="${k==='grid'?'The grid below':k==='groove'?'A groove from your pool: its timing becomes the grid':'The hits of another track: its notes, or the hits found in its audio'}">${l}</button>`).join('')}</div>${O.src==='groove'?`<select data-pq="gv" aria-label="Groove">${GL.map((x,i)=>`<option value="${i}"${i===O.gv?' selected':''}>${esc(x[0])}</option>`).join('')}</select>`:O.src==='track'?`<select data-pq="tk" aria-label="Track">${TR.map(t=>`<option value="${t.id}"${t.id===O.tk?' selected':''}>${esc(t.name)}</option>`).join('')}</select>`:''}</div>`;
  return srow+`<div class="seg fsg pqg">${[[0,'Snap'],""")
rep("""<div class="pqck">${ck('st','Starts','Move note starts to the grid; the length stays')}""",
    """${au?`<div class="pqck">${ck('au','Straight or triplet by itself','Per beat, picks the straight or the triplet grid, whichever fits what was played. Off while swing is used')}</div>`:''}<div class="pqck">${ck('st','Starts','Move note starts to the grid; the length stays')}""")
rep("const g=e.target.closest('[data-pqg]'),m=e.target.closest('[data-pqm]'),a=e.target.closest('button[data-pq]');",
    "const g=e.target.closest('[data-pqg]'),m=e.target.closest('[data-pqm]'),a=e.target.closest('button[data-pq]'),sc=e.target.closest('[data-pqs]');if(sc){PQZ.o.src=sc.dataset.pqs;pqzSave();pqzPreview();feelDraw();return}")
rep("P.addEventListener('change',e=>{if(e.target.closest('input[data-pq]'))pqzSave()})}",
    "P.addEventListener('change',e=>{const q=e.target.closest('select[data-pq]');if(q){PQZ.o[q.dataset.pq]=q.dataset.pq==='gv'?+q.value:q.value;pqzSave();pqzPreview();feelDraw();return}if(e.target.closest('input[data-pq]'))pqzSave()})}")
rep("#feelP .pqh{font:","#feelP .pqsrc{display:flex;align-items:center;gap:8px}#feelP .pqsrc>span{color:#c9cdd8;white-space:nowrap}#feelP .pqsrc .seg{flex:1}#feelP .pqsrc select{max-width:130px;min-height:26px}#feelP .pqh{font:")
open(p,'w',encoding='utf-8').write(s);print('ok')
