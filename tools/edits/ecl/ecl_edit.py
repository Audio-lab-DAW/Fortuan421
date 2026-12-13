# task ECL (Ilja 13 Dec): the left negative space of the arrangement is kept free for a future dock area.
# 1) empty track rows are plain: no hint text, no W11 tick marks along the bottom
# 2) the empty "new track" box and the Master lane (grey background, loudness map, label) start at the song start (bar 1), not at the left edge.
# Run from the repo root; idempotent, each part guarded by its own marker.
import sys,re
p='index.html';s=open(p,encoding='utf-8').read();done=[]
def rep(a,b):
  global s
  assert s.count(a)==1,(s.count(a),a[:100]);s=s.replace(a,b)
if '/* task ECL: empty rows' not in s:
  pat=re.compile(r"    if\(!t\.clips\.length&&_h>=30&&!\(REC\.on&&t\.arm\)\)\{scLane\(g,y,w\);g\.fillStyle=upHint\(\)/\* task UP2 \*/;g\.fillText\(.*?,X0\+12,y\+_h/2\+4\)\}\n")
  assert len(pat.findall(s))==1
  s=pat.sub("    /* task ECL: empty rows stay plain: no hint text and no W11 ticks (drop and double-click still work) */\n",s,count=1);done.append('rows')
if '/* task ECL: box from the song start */' not in s:
  rep("return{x:X0+10,y:top,w:Math.max(0,Math.min(w,X0+arrW)-X0-20),h:bot-top}}",
      "const xs=X0+(0-V.x)*V.ppb,bx=Math.max(X0,xs)+10;/* task ECL: box from the song start */return{x:bx,y:top,w:Math.max(0,Math.min(w,X0+arrW)-bx-10),h:bot-top}}")
  rep("const gr=g.createLinearGradient(0,y,0,y+MH);gr.addColorStop(0,'#16181d');gr.addColorStop(1,'#0e1014');g.fillStyle=gr;g.fillRect(0,y,w,MH);",
      "const sxE=X0+(0-V.x)*V.ppb,sx=sxE>X0?sxE:0/* task ECL: grey lane and map start at the song start; left of it only the two thin lines */;const gr=g.createLinearGradient(0,y,0,y+MH);gr.addColorStop(0,'#16181d');gr.addColorStop(1,'#0e1014');g.fillStyle=gr;g.fillRect(sx,y,w-sx,MH);")
  rep("g.save();g.beginPath();g.rect(X0,y,w-X0,MH);g.clip();\n  if(UI.mapBeats!==false)","g.save();g.beginPath();g.rect(Math.max(X0,sx),y,w-Math.max(X0,sx),MH);g.clip();\n  if(UI.mapBeats!==false)")
  assert s.count("Math.max(X0,0)+10")==3;s=s.replace("Math.max(X0,0)+10","(Math.max(X0,X0+(0-V.x)*V.ppb))+10")  # label of the Master lane (base, MPQ state, loudness override) starts at the song start
  done.append('master')
if not done: print('already applied');sys.exit(0)
ver=re.search(r"const VERSION='(\d+)\.(\d+)'",s)
nv=ver.group(1)+'.'+str(int(ver.group(2))+1)
s=s.replace(ver.group(0),"const VERSION='"+nv+"'",1)
open(p,'w',encoding='utf-8').write(s);print('applied',done,'version',nv)
