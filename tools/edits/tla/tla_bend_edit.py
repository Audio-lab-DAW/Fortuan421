import sys
p=sys.argv[1]+'/index.html';s=open(p).read()
a="R=asmFlatten(seg).map(q=>{const x=u(q);return{...q,v:x<lo||x>hi?q.v:clamp(q.v+T.bend/100*.5*Math.sin(Math.PI*w(x)),0,1)}})}"
b="R=asmFlatten(seg).map(q=>{const x=u(q);if(x<lo||x>hi)return q;/* pulls toward the top (+) or the bottom (-) in proportion, so a full bend can bring any hump completely down or up */const kk=T.bend/100*Math.sin(Math.PI*w(x));return{...q,v:clamp(kk>=0?q.v+(1-q.v)*kk:q.v+q.v*kk,0,1)}})}"
if b not in s:
    assert s.count(a)==1,s.count(a)
    s=s.replace(a,b)
open(p,'w').write(s)
