import sys,re
p=sys.argv[1]+'/index.html';s=open(p).read()
def rep(a,b):
    global s
    if b in s:return
    assert s.count(a)==1,(s.count(a),a[:50]);s=s.replace(a,b)
rep("const x=clamp(e.offsetX/Math.max(1,pd.clientWidth),0,1),y=clamp(e.offsetY/Math.max(1,pd.clientHeight),0,1)","const zz=ZOOM||1,x=clamp(e.offsetX/Math.max(1,pd.clientWidth*zz),0,1),y=clamp(e.offsetY/Math.max(1,pd.clientHeight*zz),0,1)")
rep("asmpad{position:relative;height:44px","asmpad{position:relative;height:92px")
rep("asmpw{display:grid;grid-template-columns:auto 1fr 28px","asmpw{grid-column:1/-1;display:grid;grid-template-columns:auto 1fr 28px")
open(p,'w').write(s)
