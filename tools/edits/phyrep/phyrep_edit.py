# task PHYREP (13 Dec): Filament and Resonant Matter pictures on 421Thalamus. The engine sends 64 numbers per report
# (native/instruments/fila.cpp and rmat.cpp, "Display report"), the page expected another layout (fila 38, rmat 72), so
# Filament drew a flat line and Resonant Matter never went live. phyConv maps the engine's 64 numbers to the page's layout.
import sys, pathlib
p = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else 'index.html'); s = p.read_text(encoding='utf-8')
def rep(old, new, n=1):
    global s
    c = s.count(old)
    if c != n: sys.exit('expected %d match(es), got %d: %s' % (n, c, old[:90]))
    s = s.replace(old, new)
if 'function phyConv(' in s: sys.exit('already applied')
# 1) the converter, next to phyRep
rep("function phyRep(id,n){",
"""/* task PHYREP: the engine's report (64 numbers, see native/instruments/fila.cpp / rmat.cpp) to the page's layout; null = nothing sounds
   (the picture then shows the instrument at rest from its knobs) */
const PHYCV={pk:new Map()};
function phyConv(type,a,id){if(!a||typeof a.length!=='number'||a.length<64)return null;const o=a.length-64,q=i=>{const x=+a[o+i];return Number.isFinite(x)?x:0};
  if(type==='fila'){if(q(5)<1)return null;const v=new Float32Array(38);let m=0;for(let i=0;i<32;i++)m=Math.max(m,Math.abs(q(16+i)));
    /* the string's own size, kept on screen: a slow-falling peak per track so a quiet string still shows and a loud one never leaves the box */
    const k=String(id),pk=Math.max(m,(PHYCV.pk.get(k)||0)*.97,.02);PHYCV.pk.set(k,pk);const sc=.9/pk*Math.min(1,.35+m/pk*.65);
    for(let i=0;i<32;i++)v[i]=Math.max(-1,Math.min(1,q(16+i)*sc));for(let k2=0;k2<6;k2++)v[32+k2]=k2<q(6)?Math.max(0,Math.min(1,(q(8+k2)+60)/60)):0;return v}
  if(type==='rmat'){if(q(4)<1)return null;const v=new Float32Array(72);for(let i=0;i<64;i++)v[i]=i<48?Math.max(-90,q(16+i)):-90;let m=0;for(let j=0;j<8;j++)m=Math.max(m,q(8+j));
    for(let j=0;j<8;j++)v[64+j]=m>0?Math.max(0,Math.min(1,q(8+j)/m)):0;return v}
  return null}
function phyRep(id,n){""")
# 2) effect path (dr)
rep("function phyFeed(id,a,n){if(!a||typeof a.length!=='number'||a.length<n)return false;",
"function phyFeed(id,a,n,ty){if(ty==='fila'||ty==='rmat'){const cv=phyConv(ty,a,'fx'+id);if(!cv){PHY.st.delete(String(id));return false}a=cv}if(!a||typeof a.length!=='number'||a.length<n)return false;")
rep("if(q&&PHY.reg[q].rep)phyFeed(id,e.dr[id],PHY.reg[q].rep)","if(q&&PHY.reg[q].rep)phyFeed(id,e.dr[id],PHY.reg[q].rep,q)")
# 3) instrument path (di)
rep("N=rr&&rr.rep||72;if(a&&typeof a.length==='number'&&a.length>=N){",
"N=rr&&rr.rep||72;const ty=tt&&tt.inst&&tt.inst.preset;let a=a0;if(ty==='fila'||ty==='rmat'){a=phyConv(ty,a0,id);if(!a){PHYI.st.delete(id);continue}}if(a&&typeof a.length==='number'&&a.length>=N){")
rep("if(phiIs(id)){const a=e.di[id],tt=","if(phiIs(id)){const a0=e.di[id],tt=")
# 4) Resonant Matter's picture moves while it sounds: each drawn mode swings at its own rate (only with a live report)
rep("const lvl=i=>v?Math.max(0,Math.min(1,(v[i]+60)/60)):(i===0?.9:Math.max(.1,.6-i*.08));",
"const lvl=i=>v?Math.max(0,Math.min(1,(v[i]+60)/60)):(i===0?.9:Math.max(.1,.6-i*.08)),tS=performance.now()/1000,sw=k=>v?Math.cos(tS*(6+k*4.3)+k):1,swa=k=>v?.7+.3*Math.abs(sw(k)):1;")
rep("yy=y+Math.sin(u*PI*(k+1)+(s==='Bar'?0:0))*(6+a*10)*(1-.12*k);","yy=y+Math.sin(u*PI*(k+1))*(6+a*10)*(1-.12*k)*sw(k);")
rep("const a=lvl(k),m=1+(k%2),q=1+Math.floor(k/2);g.globalAlpha=.2+.7*a;","const a=lvl(k),m=1+(k%2),q=1+Math.floor(k/2);g.globalAlpha=(.2+.7*a)*swa(k);")
rep("for(let k=0;k<Math.min(4,rt.length);k++){const a=lvl(k);g.globalAlpha=.2+.7*a;g.strokeStyle=k?un:'#ffd68a';g.beginPath();g.ellipse(",
"for(let k=0;k<Math.min(4,rt.length);k++){const a=lvl(k);g.globalAlpha=(.2+.7*a)*swa(k);g.strokeStyle=k?un:'#ffd68a';g.beginPath();g.ellipse(")
rep("const a=lvl(k);g.globalAlpha=.2+.7*a;g.strokeStyle=k?un:'#ffd68a';\n    if(k>0)","const a=lvl(k);g.globalAlpha=(.2+.7*a)*swa(k);g.strokeStyle=k?un:'#ffd68a';\n    if(k>0)")
p.write_text(s, encoding='utf-8'); print('ok')
