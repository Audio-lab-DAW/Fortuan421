import sys
p=sys.argv[1]+'/index.html';s=open(p).read()
def rep(a,b):
    global s
    if b in s:return
    assert s.count(a)==1,a[:60]
    s=s.replace(a,b)
rep("c.env=c.env||{};c.env[W.ek]=pts.map(q=>({...q,b:Math.max(0,Math.min(c.len,q.b-a))}))}",
"c.env=c.env||{};/* rewriting the dots in place: leftover cover pieces / block of an older drag would cut them into stacked envelopes */W.oc=W.oc||new Map();if(!W.oc.has(c.id))W.oc.set(c.id,{cov:c.envCov&&c.envCov[W.ek]?JSON.parse(JSON.stringify(c.envCov[W.ek])):null,box:c.envBox&&c.envBox[W.ek]?{...c.envBox[W.ek]}:null});if(c.envCov)delete c.envCov[W.ek];if(c.envBox)delete c.envBox[W.ek];c.env[W.ek]=pts.map(q=>({...q,b:Math.max(0,Math.min(c.len,q.b-a))}))}")
rep("cc.env=cc.env||{};cc.env[W.ek]=o?asmCl(o):[]}dirty=true;changed(false)}",
"cc.env=cc.env||{};cc.env[W.ek]=o?asmCl(o):[];const oc=W.oc&&W.oc.get(cc.id);if(oc){if(oc.cov){cc.envCov=cc.envCov||{};cc.envCov[W.ek]=JSON.parse(JSON.stringify(oc.cov))}if(oc.box){cc.envBox=cc.envBox||{};cc.envBox[W.ek]={...oc.box}}}}dirty=true;changed(false)}")
open(p,'w').write(s)
