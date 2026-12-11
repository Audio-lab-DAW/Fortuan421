import sys
p=sys.argv[1]+'/index.html';s=open(p).read()
def rep(a,b):
    global s
    if b in s:return
    assert s.count(a)==1,(s.count(a),a[:70]);s=s.replace(a,b)
rep("bend:T0.bend-(t0?t0.bend:0)};if(r.b-r.a<=1e-6||L.length<2)return;","bend:T0.bend-(t0?t0.bend:0),warp:(T0.warp||0)-(t0?t0.warp||0:0)};if(r.b-r.a<=1e-6||L.length<2)return;")
rep("  else if(kind==='flip')R=seg.map(q=>({...q,v:clamp(2*m-q.v,0,1)}));","  else if(kind==='warp'){/* Warp (Ilja, 11 Dec): every dot of the range moves along the time axis by a power law, the two ends stay: right = dots slide right (far ones close up, near ones spread), left = mirror. Nothing removed. */const pw=Math.pow(2,-T.warp/70);R=seg.map(q=>({...q,b:r.a+len*Math.pow(clamp(u(q),0,1),pw)}))}\n  else if(kind==='flip')R=seg.map(q=>({...q,v:clamp(2*m-q.v,0,1)}));")
rep("for(const k of['phase','scale','off','tilt','bend']){","for(const k of['phase','warp','scale','off','tilt','bend']){")
rep("${sl('t_phase','Phase',0,360,tl.phase||0,'°')}</div>","${sl('t_phase','Phase',0,360,tl.phase||0,'°')}${sl('t_warp','Warp',-100,100,tl.warp||0,'%')}</div>")
rep("const asmND={scale:0,off:0,tilt:0,bend:0,phase:0};","const asmND={scale:0,off:0,tilt:0,bend:0,phase:0,warp:0};")
open(p,'w').write(s)
