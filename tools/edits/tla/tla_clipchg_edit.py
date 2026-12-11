import sys
p=sys.argv[1]+'/index.html';s=open(p).read()
def rep(a,b):
    global s
    if b in s:return
    assert s.count(a)==1,a[:70]
    s=s.replace(a,b)
rep("const keep=dst.env&&typeof dst.env==='object'?dst.env:{};for(const k of Object.keys(keep))if(!(k in E))keep[k]=[];for(const k in E)keep[k]=E[k];dst.env=keep}}",
"const keep=dst.env&&typeof dst.env==='object'?dst.env:{};for(const k of Object.keys(keep))if(!(k in E))keep[k]=[];for(const k in E)keep[k]=E[k];dst.env=keep;for(const k of Object.keys(keep))if(typeof tlCopyExtra==='function')tlCopyExtra(src,dst,k,sh)}}")
rep("d.env[k]=Array.isArray(p)?p.map(q=>Object.assign({},q,{b:Math.round((q.b+sh)*1e6)/1e6})):[];try{uvATouch(k,t)}catch(e){}}",
"d.env[k]=Array.isArray(p)?p.map(q=>Object.assign({},q,{b:Math.round((q.b+sh)*1e6)/1e6})):[];if(typeof tlCopyExtra==='function')tlCopyExtra(src,d,k,sh);try{uvATouch(k,t)}catch(e){}}")
rep("d.env[W.ek]=(c.env&&c.env[W.ek]||[]).map(q=>({...q,b:Math.round((q.b+sh)*1e6)/1e6}));try{uvATouch(W.ek,t)}catch(e){}}",
"d.env[W.ek]=(c.env&&c.env[W.ek]||[]).map(q=>({...q,b:Math.round((q.b+sh)*1e6)/1e6}));if(typeof tlCopyExtra==='function')tlCopyExtra(c,d,W.ek,sh);try{uvATouch(W.ek,t)}catch(e){}}")
# split: both halves start clean (the cut shape stays, blocks and cover ranges of the old clip no longer fit)
rep("c.env[k]=pts.filter(q=>q.b<loc).concat([{b:loc,v}]);c2.env[k]=[{b:0,v}].concat(pts.filter(q=>q.b>loc).map(q=>({b:q.b-loc,v:q.v})))}\n  t.clips.push(c2);return true}",
"c.env[k]=pts.filter(q=>q.b<loc).concat([{b:loc,v}]);c2.env[k]=[{b:0,v}].concat(pts.filter(q=>q.b>loc).map(q=>({b:q.b-loc,v:q.v})))}\n  delete c.envCov;delete c.envBox;delete c2.envCov;delete c2.envBox;/* task TLA: blocks and cover ranges belong to the unsplit clip */\n  t.clips.push(c2);return true}")
rep("function dupClip(t,c){const k=JSON.parse(JSON.stringify(c));k.id=rid();",
"function dupClip(t,c){const k=JSON.parse(JSON.stringify(c));k.id=rid();for(const q in k.envCov||{})for(const x of k.envCov[q])if(x.by===c.id)x.by=k.id;")
rep("if(sel){rr(g,G.x+.75,G.y+.75,G.w-1.5,G.h-1.5,CR);g.strokeStyle=lkSel(.22);g.lineWidth=4;g.stroke();g.strokeStyle='rgba(0,0,0,.55)';g.lineWidth=2.6;g.stroke();g.strokeStyle=lkT().sel;g.lineWidth=1.4;g.stroke()}",
"if(sel){const SCL=tlClipSel(col);rr(g,G.x+.75,G.y+.75,G.w-1.5,G.h-1.5,CR);g.strokeStyle=SCL.g(.22);g.lineWidth=4;g.stroke();g.strokeStyle='rgba(0,0,0,.55)';g.lineWidth=2.6;g.stroke();g.strokeStyle=SCL.c;g.lineWidth=1.4;g.stroke()}")
open(p,'w').write(s)
